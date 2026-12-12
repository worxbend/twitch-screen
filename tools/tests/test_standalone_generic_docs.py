"""Smartwatch / standalone-generic documentation must stay aligned with code and CI."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]


class StandaloneGenericDocsTests(unittest.TestCase):
    def test_documents_smartwatch_faces_aip_api_and_chillmate_contract(self):
        text = (ROOT / 'docs/guides/standalone-generic.md').read_text()
        for required in ('clock', 'weather', 'sensors', 'combined',
                         'Chillmate', 'mijia_temperature_celsius',
                         'UAH/USD', 'AIP-136', '/v1/display:apply',
                         '/v1/sources:refresh', '/v1/config:reset',
                         'apiKeySet', 'twitch-screen-ctl'):
            with self.subTest(required=required):
                self.assertIn(required, text)
        self.assertNotIn('picsum.photos', text.lower())
        self.assertNotIn('192.168.', text)

    def test_discoverable_across_guides_and_readme(self):
        for name in ('docs/README.md', 'docs/guides/widgets.md',
                     'twitch-screen-firmware/README.md'):
            with self.subTest(path=name):
                text = (ROOT / name).read_text()
                self.assertIn('standalone-generic.md', text)
                self.assertNotIn('Generic orbit,', text)

        config_cpp = (ROOT / 'twitch-screen-firmware/src/watch_config.cpp').read_text()
        self.assertNotIn('192.168.', config_cpp)
        self.assertIn('cfg.sensors.enabled = false', config_cpp)

    def test_actual_generic_environment_is_in_ci(self):
        workflow = (ROOT / '.github/workflows/ci.yml').read_text()
        self.assertIn('pio test -e native-generic', workflow)


if __name__ == '__main__':
    unittest.main()
