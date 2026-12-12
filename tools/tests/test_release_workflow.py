"""Contracts and packaging smoke tests for Linux release artifacts and release.yml."""
import hashlib
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import tarfile
import tempfile
import unittest

try:
    from .test_ci_workflow import job_blocks, run_script, step_blocks
except ImportError:
    from test_ci_workflow import job_blocks, run_script, step_blocks

ROOT = Path(__file__).resolve().parents[2]
RELEASE_WORKFLOW = ROOT / ".github/workflows/release.yml"
PACKAGER = ROOT / "tools/build_release_artifacts.py"


class ReleaseWorkflowTests(unittest.TestCase):
    def test_release_workflow_keeps_pinned_actions_least_privilege_and_linux_targets(self):
        text = RELEASE_WORKFLOW.read_text(encoding="utf-8")
        self.assertRegex(text, r"(?m)^permissions:\n  contents: read$")
        self.assertRegex(text, r"(?m)^defaults:\n  run:\n    shell: bash$")
        self.assertNotIn("pull_request_target:", text)
        self.assertNotIn("pages: write", text)
        self.assertNotIn("deploy-pages@", text)

        jobs = job_blocks(text)
        self.assertEqual(set(jobs), {"build", "publish"})
        self.assertNotIn("contents: write", jobs["build"])
        self.assertIn("contents: write", jobs["publish"])
        self.assertIn("--prerelease", jobs["publish"])
        self.assertIn("--verify-tag", jobs["publish"])
        self.assertIn("sha256sum -c SHA256SUMS.txt", jobs["build"])
        self.assertIn("sha256sum -c SHA256SUMS.txt", jobs["publish"])

        for name, job in jobs.items():
            with self.subTest(job=name):
                self.assertIn("runs-on: ubuntu-24.04", job)
                self.assertRegex(job, r"(?m)^    timeout-minutes: [1-9][0-9]*$")
                self.assertNotRegex(job, r"(?m)^\s+continue-on-error:")
                for step in step_blocks(job):
                    uses = re.search(r"(?m)^\s+(?:- )?uses: ([^\s#]+)", step)
                    if uses:
                        self.assertRegex(uses[1], r"^[\w.-]+/[\w./-]+@[0-9a-f]{40}$")
                        if uses[1].startswith("actions/checkout@"):
                            self.assertIn("persist-credentials: false", step)
                    self.assertNotIn("${{", run_script(step), "workflow expressions must enter shell via env")


class ReleasePackagerTests(unittest.TestCase):
    def test_rejects_unsafe_version_and_missing_inputs(self):
        with tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR")) as tmp:
            root = Path(tmp)
            jar = root / "out.jar"
            tar = root / "image.tar"
            jar.write_bytes(b"fake-jar")
            tar.write_bytes(b"fake-tar")
            for bad in ("../escape", "v1 0", "", ".hidden", "a" * 65):
                with self.subTest(version=bad):
                    res = subprocess.run(
                        [
                            sys.executable,
                            str(PACKAGER),
                            "--version",
                            bad,
                            "--relay-jar",
                            str(jar),
                            "--docker-image-tar",
                            str(tar),
                            "--output-dir",
                            str(root / "out"),
                        ],
                        capture_output=True,
                        text=True,
                        timeout=15,
                    )
                    self.assertNotEqual(res.returncode, 0)

    def test_packages_valid_linux_jar_docker_cli_and_all_in_one_bundle(self):
        version = "v0.2.0-rc.1"
        with tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR")) as tmp:
            root = Path(tmp)
            jar = root / "out.jar"
            docker_tar = root / "image.tar"
            dist = root / "dist"
            jar.write_bytes(b"PK\x03\x04dummy-jar-bytes")
            docker_tar.write_bytes(b"dummy-docker-save-tar")

            res = subprocess.run(
                [
                    sys.executable,
                    str(PACKAGER),
                    "--version",
                    version,
                    "--relay-jar",
                    str(jar),
                    "--docker-image-tar",
                    str(docker_tar),
                    "--output-dir",
                    str(dist),
                ],
                capture_output=True,
                text=True,
                timeout=30,
            )
            self.assertEqual(res.returncode, 0, res.stderr)

            expected = {
                f"twitch-screen-relay-{version}.jar",
                f"twitch-screen-relay-docker-{version}-linux-amd64.tar.gz",
                f"twitch-screen-ctl-{version}-linux",
                f"twitch-screen-ctl-{version}-linux.tar.gz",
                f"twitch-screen-bundle-{version}-linux-amd64.tar.gz",
                "SHA256SUMS.txt",
            }
            self.assertEqual({p.name for p in dist.iterdir()}, expected)

            # Verify SHA256SUMS matches every produced artifact
            sums_lines = [line.strip() for line in (dist / "SHA256SUMS.txt").read_text().splitlines() if line.strip()]
            self.assertEqual(len(sums_lines), 5)
            for line in sums_lines:
                digest, fname = line.split("  ", 1)
                self.assertEqual(digest, hashlib.sha256((dist / fname).read_bytes()).hexdigest())

            # Verify Linux CLI zipapp is directly executable and supports --version / --help
            cli_bin = dist / f"twitch-screen-ctl-{version}-linux"
            self.assertEqual(stat.S_IMODE(cli_bin.stat().st_mode), 0o755)
            ver_run = subprocess.run([str(cli_bin), "--version"], capture_output=True, text=True, timeout=10)
            self.assertEqual(ver_run.returncode, 0, ver_run.stderr)
            self.assertEqual(ver_run.stdout.strip(), "0.1.0")
            help_run = subprocess.run([str(cli_bin), "--help"], capture_output=True, text=True, timeout=10)
            self.assertEqual(help_run.returncode, 0, help_run.stderr)
            self.assertIn("--device", help_run.stdout)
            self.assertIn("--relay", help_run.stdout)

            # Inspect all-in-one bundle contents and verify no private/firmware/CAD leaks
            bundle_extract = root / "bundle"
            bundle_extract.mkdir()
            with tarfile.open(dist / f"twitch-screen-bundle-{version}-linux-amd64.tar.gz", "r:gz") as tf:
                names = tf.getnames()
                tf.extractall(bundle_extract, filter="data")

            prefix = f"twitch-screen-{version}"
            for required_member in (
                f"{prefix}/compose.yaml",
                f"{prefix}/.env.example",
                f"{prefix}/tools/compose.py",
                f"{prefix}/deploy/private-https/compose.yaml",
                f"{prefix}/deploy/private-https/Caddyfile",
                f"{prefix}/docker/twitch-screen-relay-image.tar",
                f"{prefix}/jar/twitch-screen-relay-{version}.jar",
                f"{prefix}/bin/twitch-screen-ctl",
                f"{prefix}/examples/desk-profile.example.toml",
                f"{prefix}/start-docker.sh",
                f"{prefix}/start-jar.sh",
                f"{prefix}/README.txt",
            ):
                self.assertIn(required_member, names)

            for forbidden in (".env", "credentials.h", ".bin", ".stl", ".3mf", ".fcstd"):
                for name in names:
                    if name.endswith(".env.example"):
                        continue
                    self.assertFalse(name.endswith(forbidden), f"Forbidden release member: {name}")

            compose_text = (bundle_extract / prefix / "compose.yaml").read_text(encoding="utf-8")
            self.assertIn(f"image: twitch-screen-relay:{version}", compose_text)
            self.assertNotIn("build: .", compose_text)

            bundled_cli = bundle_extract / prefix / "bin" / "twitch-screen-ctl"
            bundled_help = subprocess.run([str(bundled_cli), "--help"], capture_output=True, text=True, timeout=10)
            self.assertEqual(bundled_help.returncode, 0, bundled_help.stderr)


if __name__ == "__main__":
    unittest.main()
