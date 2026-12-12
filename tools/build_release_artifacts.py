#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Build Linux release artifacts: relay fat JAR, Docker/JAR tarballs, Linux CLI zipapp, and all-in-one bundle."""
import argparse
import hashlib
import io
import os
from pathlib import Path
import re
import shutil
import stat
import sys
import tarfile
import tempfile
import zipapp

REPO_ROOT = Path(__file__).resolve().parents[1]
RELAY_DIR = REPO_ROOT / "twitch-screen-relay"
CTL_DIR = REPO_ROOT / "twitch-screen-ctl"
VERSION_RE = re.compile(r"^[A-Za-z0-9][A-Za-z0-9._-]{0,63}$")
ARCHIVE_MTIME = 1700000000


def validate_version(version: str) -> str:
    """Reject empty, whitespace-containing, or path-unsafe version strings."""
    if not VERSION_RE.fullmatch(version) or ".." in version:
        raise ValueError(
            "Invalid version string; expected 1-64 characters of [A-Za-z0-9._-] without '..'."
        )
    return version


def ensure_regular_file(path: Path, label: str) -> Path:
    """Resolve and verify an input artifact path is an existing regular file."""
    resolved = path.resolve()
    if not resolved.is_file():
        raise ValueError(f"{label} does not exist or is not a regular file: {path}")
    return resolved


def render_release_compose(compose_text: str, image_ref: str) -> str:
    """Replace source build directive with a preloaded image reference in compose.yaml."""
    replaced, count = re.subn(r"(?m)^(\s*)build:\s*\.\s*$", rf"\1image: {image_ref}", compose_text, count=1)
    if count != 1:
        raise ValueError("Expected exactly one 'build: .' directive in compose.yaml")
    return replaced


def build_cli_zipapp(output_path: Path) -> None:
    """Package pure-stdlib twitch-screen-ctl as a Linux executable Python 3.12+ zipapp."""
    src_pkg = CTL_DIR / "src" / "twitch_screen_ctl"
    if not src_pkg.is_dir():
        raise ValueError(f"Control CLI package directory missing: {src_pkg}")
    with tempfile.TemporaryDirectory(prefix="ts-ctl-zipapp-") as tmp:
        stage = Path(tmp) / "pkg"
        shutil.copytree(
            src_pkg,
            stage / "twitch_screen_ctl",
            ignore=shutil.ignore_patterns("__pycache__", "*.pyc", "*.pyo"),
        )
        zipapp.create_archive(
            stage,
            target=output_path,
            interpreter="/usr/bin/env python3",
            main="twitch_screen_ctl.cli:main",
            compressed=True,
        )
    output_path.chmod(0o755)


def _add_bytes(tar: tarfile.TarFile, arcname: str, data: bytes, mode: int = 0o644) -> None:
    """Add an in-memory payload as a deterministic regular file entry in a tar archive."""
    info = tarfile.TarInfo(name=arcname)
    info.size = len(data)
    info.mode = mode
    info.mtime = ARCHIVE_MTIME
    info.uid = 0
    info.gid = 0
    info.uname = "root"
    info.gname = "root"
    tar.addfile(info, io.BytesIO(data))


def _add_file(tar: tarfile.TarFile, arcname: str, src: Path, mode: int | None = None) -> None:
    """Add an existing regular file with normalized ownership and permissions."""
    resolved = ensure_regular_file(src, f"archive input ({arcname})")
    file_mode = mode if mode is not None else (0o755 if os.access(resolved, os.X_OK) else 0o644)
    info = tarfile.TarInfo(name=arcname)
    info.size = resolved.stat().st_size
    info.mode = file_mode
    info.mtime = ARCHIVE_MTIME
    info.uid = 0
    info.gid = 0
    info.uname = "root"
    info.gname = "root"
    with resolved.open("rb") as handle:
        tar.addfile(info, handle)


def _relay_bundle_files(version: str, relay_jar: Path, docker_tar: Path) -> list[tuple[str, bytes | Path, int]]:
    """Build deterministic archive member list for the relay Docker + JAR bundle."""
    image_ref = f"twitch-screen-relay:{version}"
    compose_raw = (RELAY_DIR / "compose.yaml").read_text(encoding="utf-8")
    compose_rendered = render_release_compose(compose_raw, image_ref).encode("utf-8")
    jar_name = f"twitch-screen-relay-{version}.jar"

    start_docker = (
        "#!/usr/bin/env bash\n"
        "set -euo pipefail\n"
        'ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"\n'
        'cd "$ROOT"\n'
        'docker load -i "$ROOT/docker/twitch-screen-relay-image.tar"\n'
        'exec python3 "$ROOT/tools/compose.py" --env-file "${ENV_FILE:-$ROOT/.env.example}" up -d\n'
    ).encode("utf-8")

    start_jar = (
        "#!/usr/bin/env bash\n"
        "set -euo pipefail\n"
        'ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"\n'
        'cd "$ROOT"\n'
        f'exec java ${{JAVA_OPTS:-}} -jar "$ROOT/jar/{jar_name}"\n'
    ).encode("utf-8")

    return [
        ("compose.yaml", compose_rendered, 0o644),
        (".env.example", RELAY_DIR / ".env.example", 0o644),
        ("tools/compose.py", RELAY_DIR / "tools" / "compose.py", 0o755),
        ("deploy/private-https/compose.yaml", RELAY_DIR / "deploy" / "private-https" / "compose.yaml", 0o644),
        ("deploy/private-https/Caddyfile", RELAY_DIR / "deploy" / "private-https" / "Caddyfile", 0o644),
        ("deploy/private-https/README.md", RELAY_DIR / "deploy" / "private-https" / "README.md", 0o644),
        ("docker/twitch-screen-relay-image.tar", docker_tar, 0o644),
        (f"jar/{jar_name}", relay_jar, 0o644),
        ("start-docker.sh", start_docker, 0o755),
        ("start-jar.sh", start_jar, 0o755),
    ]


def _write_tar_gz(archive_path: Path, prefix: str, entries: list[tuple[str, bytes | Path, int]]) -> None:
    """Write a deterministic gzip-compressed tar archive under a single top-level directory."""
    with tarfile.open(archive_path, "w:gz", format=tarfile.USTAR_FORMAT) as tar:
        for rel_name, content, mode in entries:
            arcname = f"{prefix}/{rel_name}"
            if isinstance(content, (bytes, bytearray)):
                _add_bytes(tar, arcname, bytes(content), mode)
            else:
                _add_file(tar, arcname, content, mode)


def _relay_readme_bytes(version: str, include_cli: bool) -> bytes:
    """Generate concise Linux quickstart instructions embedded inside release tarballs."""
    lines = [
        f"Twitch Screen Relay Bundle ({version} - Linux)",
        "=" * 48,
        "",
        "Quick start (Docker, loopback only, Twitch disabled):",
        "  ./start-docker.sh",
        "",
        "Quick start (Standalone JAR, requires Java 25):",
        "  RELAY_TWITCH_MODE=simulated ./start-jar.sh",
        "",
        "Open Admin Panel: http://127.0.0.1:8080/",
        "Open Swagger UI:  http://127.0.0.1:8080/docs",
        "",
        "To connect a physical ESP32 on your trusted LAN, copy .env.example to .env.local,",
        "set RELAY_BIND_IP and matching RELAY_HTTP_ALLOWED_HOSTS / RELAY_HTTP_ALLOWED_ORIGINS,",
        "then run: ENV_FILE=.env.local ./start-docker.sh",
    ]
    if include_cli:
        lines.extend([
            "",
            "Control CLI (Linux, Python 3.12+ stdlib):",
            "  ./bin/twitch-screen-ctl --help",
            "  ./bin/twitch-screen-ctl --relay http://127.0.0.1:8080 dashboard get",
            "  ./bin/twitch-screen-ctl --device http://<esp32-ip> watch status",
            "  ./bin/twitch-screen-ctl --relay http://127.0.0.1:8080 profile apply examples/desk-profile.example.toml",
        ])
    return ("\n".join(lines) + "\n").encode("utf-8")


def _cli_readme_bytes(version: str) -> bytes:
    """Generate concise Linux CLI instructions embedded inside the CLI tarball."""
    lines = [
        f"twitch-screen-ctl ({version} - Linux standalone zipapp)",
        "=" * 52,
        "",
        "Requires Python 3.12+ (zero third-party packages).",
        "",
        "Run directly:",
        "  ./twitch-screen-ctl --help",
        "  ./twitch-screen-ctl --device http://<esp32-ip> watch display --mode combined --theme solar --apply",
        "  ./twitch-screen-ctl --relay http://127.0.0.1:8080 profile apply examples/desk-profile.example.toml",
        "",
        "Install to ~/.local/bin (or set PREFIX=/usr/local):",
        "  ./install.sh",
    ]
    return ("\n".join(lines) + "\n").encode("utf-8")


def build_release_artifacts(
    version: str, relay_jar: Path, docker_image_tar: Path, output_dir: Path
) -> list[Path]:
    """Assemble all Linux release artifacts and SHA256SUMS.txt into output_dir."""
    ver = validate_version(version)
    jar_src = ensure_regular_file(relay_jar, "relay assembly JAR")
    docker_src = ensure_regular_file(docker_image_tar, "relay Docker image tar")

    out = output_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)

    jar_out = out / f"twitch-screen-relay-{ver}.jar"
    shutil.copyfile(jar_src, jar_out)

    cli_bin = out / f"twitch-screen-ctl-{ver}-linux"
    build_cli_zipapp(cli_bin)

    cli_install = (
        "#!/usr/bin/env bash\n"
        "set -euo pipefail\n"
        'ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"\n'
        'TARGET_DIR="${PREFIX:-$HOME/.local}/bin"\n'
        'mkdir -p "$TARGET_DIR"\n'
        'install -m 0755 "$ROOT/twitch-screen-ctl" "$TARGET_DIR/twitch-screen-ctl"\n'
        'echo "Installed $TARGET_DIR/twitch-screen-ctl"\n'
    ).encode("utf-8")

    cli_tar = out / f"twitch-screen-ctl-{ver}-linux.tar.gz"
    _write_tar_gz(
        cli_tar,
        f"twitch-screen-ctl-{ver}-linux",
        [
            ("twitch-screen-ctl", cli_bin, 0o755),
            ("examples/desk-profile.example.toml", CTL_DIR / "examples" / "desk-profile.example.toml", 0o644),
            ("install.sh", cli_install, 0o755),
            ("README.txt", _cli_readme_bytes(ver), 0o644),
        ],
    )

    relay_tar = out / f"twitch-screen-relay-docker-{ver}-linux-amd64.tar.gz"
    relay_entries = _relay_bundle_files(ver, jar_src, docker_src)
    _write_tar_gz(
        relay_tar,
        f"twitch-screen-relay-{ver}",
        relay_entries + [("README.txt", _relay_readme_bytes(ver, include_cli=False), 0o644)],
    )

    bundle_tar = out / f"twitch-screen-bundle-{ver}-linux-amd64.tar.gz"
    _write_tar_gz(
        bundle_tar,
        f"twitch-screen-{ver}",
        relay_entries
        + [
            ("bin/twitch-screen-ctl", cli_bin, 0o755),
            ("examples/desk-profile.example.toml", CTL_DIR / "examples" / "desk-profile.example.toml", 0o644),
            ("README.txt", _relay_readme_bytes(ver, include_cli=True), 0o644),
        ],
    )

    artifacts = [jar_out, relay_tar, cli_bin, cli_tar, bundle_tar]
    checksum_lines = []
    for artifact in sorted(artifacts, key=lambda p: p.name):
        digest = hashlib.sha256(artifact.read_bytes()).hexdigest()
        checksum_lines.append(f"{digest}  {artifact.name}")
    sums_path = out / "SHA256SUMS.txt"
    sums_path.write_text("\n".join(checksum_lines) + "\n", encoding="utf-8")
    return sorted(artifacts, key=lambda p: p.name) + [sums_path]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", required=True, help="Release version identifier (e.g. v0.2.0)")
    parser.add_argument("--relay-jar", type=Path, required=True, help="Path to Mill assembly JAR")
    parser.add_argument("--docker-image-tar", type=Path, required=True, help="Path to docker save tarball")
    parser.add_argument("--output-dir", type=Path, required=True, help="Destination directory for release assets")
    args = parser.parse_args(argv)
    try:
        produced = build_release_artifacts(args.version, args.relay_jar, args.docker_image_tar, args.output_dir)
    except (ValueError, OSError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2
    for item in produced:
        mode = stat.S_IMODE(item.stat().st_mode)
        print(f"{item.name} ({item.stat().st_size} bytes, mode {oct(mode)})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
