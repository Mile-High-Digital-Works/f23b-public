# SPDX-License-Identifier: MIT
import io
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
import release_update as updates


class TestReleaseLookup(unittest.TestCase):
    def check(self, data):
        with patch('urllib.request.urlopen', return_value=io.BytesIO(data)) as get:
            result = updates.check_for_update('v1.6.2')
        request = get.call_args.args[0]
        self.assertEqual(request.full_url, updates.API)
        self.assertIsNone(request.data)
        self.assertEqual(get.call_count, 1)
        self.assertIn(updates.RELEASES, result)
        return result

    def test_stable_versions(self):
        for tag, expected in [('v1.6', 'newer than'), ('v1.6.2', 'share version'), ('v1.10', 'available')]:
            data = json.dumps(dict(tag_name=tag, draft=False, prerelease=False)).encode()
            self.assertIn(expected, self.check(data))

    def test_invalid_or_unpublished(self):
        for raw in [b'[]', b'garbage', b' ' * (updates.LIMIT + 1),
                    b'{"tag_name":"v2.0","draft":true,"prerelease":false}',
                    b'{"tag_name":"v2.0","draft":false,"prerelease":true}',
                    b'{"tag_name":"https://example.org","draft":false,"prerelease":false}']:
            self.assertIn('Unable', self.check(raw))

    def test_offline(self):
        with patch('urllib.request.urlopen', side_effect=TimeoutError):
            self.assertIn('Unable', updates.check_for_update('v1.6.2'))
