"""Check pilot config boundaries: no injected directives, accidental open listener or TLS bypass."""
import json
from pathlib import Path
import tempfile
import unittest
from urllib.parse import urlsplit

from create_config import create
from run_client import validate_client


class ConfigTests(unittest.TestCase):
    def test_private_authenticated_defaults(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = create(Path(tmp) / 'profile', 'vpn.example.com', 'operator@example.com')
            client = json.loads((folder / 'client.json').read_text())
            self.assertEqual(client['listen'], 'socks://127.0.0.1:1080')
            url = urlsplit(client['proxy'])
            self.assertEqual(url.scheme, 'https')
            self.assertGreaterEqual(len(url.password), 40)
            self.assertNotIn('log', client)
            caddy = (folder / 'Caddyfile').read_text()
            self.assertIn('probe_resistance', caddy)
            self.assertIn('basic_auth selfvps ' + url.password, caddy)
            self.assertNotIn('disable_insecure_upstreams_check', caddy)
            self.assertNotIn('insecure_skip_verify', caddy)
            validate_client(client)
            with self.assertRaises(FileExistsError):
                create(folder, 'vpn.example.com', 'operator@example.com')

    def test_invalid_inputs_do_not_create_files(self):
        cases = [('vpn.example.com\nrespond injected', 'a@example.com', 1080, 443),
                 ('127.0.0.1', 'a@example.com', 1080, 443),
                 ('localhost', 'a@example.com', 1080, 443),
                 ('vpn.example.com', 'a@example.com\nadmin :2019', 1080, 443),
                 ('vpn.example.com', 'a@example.com', 0, 443),
                 ('vpn.example.com', 'a@example.com', 1080, 65536)]
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp) / 'profile'
            for domain, email, listen, server in cases:
                with self.subTest(domain=domain, email=email, listen=listen, server=server):
                    with self.assertRaises(ValueError):
                        create(folder, domain, email, listen, server)
                    self.assertFalse(folder.exists())

    def test_client_launcher_rejects_unsafe_profiles(self):
        base = {'listen': 'socks://127.0.0.1:1080', 'proxy': 'https://user:secret@vpn.example.com:443'}
        for changed in ({'listen': 'socks://0.0.0.0:1080'},
                        {'proxy': 'http://user:secret@vpn.example.com:443'},
                        {'proxy': 'https://vpn.example.com:443'},
                        {'ssl-key-log-file': 'keys.txt'}):
            with self.subTest(changed=changed), self.assertRaises(ValueError):
                validate_client(dict(base, **changed))


if __name__ == '__main__':
    unittest.main()
