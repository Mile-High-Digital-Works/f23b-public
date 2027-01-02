# SPDX-License-Identifier: MIT
"""User-initiated GitHub release lookup. No installation or local file access."""
from http.client import HTTPException
import json
import re
import urllib.request

RELEASES = 'https://github.com/Mile-High-Digital-Works/f23b-public/releases/latest'
API = 'https://api.github.com/repos/Mile-High-Digital-Works/f23b-public/releases/latest'
LIMIT = 128 * 1024


def version(tag):
    if not isinstance(tag, str) or not re.fullmatch(r'v[0-9]{1,6}\.[0-9]{1,6}(?:\.[0-9]{1,6})?', tag):
        raise ValueError('Invalid stable version')
    parts = tuple(map(int, tag[1:].split('.')))
    return parts if len(parts) == 3 else (*parts, 0)


def check_for_update(current):
    """Compare the running Setup version with the public stable release on demand."""
    try:
        here = version(current)
        request = urllib.request.Request(API, headers={'Accept': 'application/vnd.github+json',
                                                      'User-Agent': 'F23B-Setup'})
        with urllib.request.urlopen(request, timeout=6) as response:
            data = response.read(LIMIT + 1)
        if len(data) > LIMIT:
            raise ValueError('Oversized response')
        record = json.loads(data)
        if not isinstance(record, dict) or record.get('prerelease') is not False or record.get('draft') is not False:
            raise ValueError('No stable release')
        tag = record.get('tag_name')
        latest = version(tag)
    except (OSError, ValueError, EOFError, HTTPException):
        return f'Unable to check for updates. Check the latest release manually at\n{RELEASES}'
    if latest > here:
        result = f'Update available. GitHub has {tag}. This Setup is {current}.'
    elif latest == here:
        result = f'This Setup and the latest GitHub release share version {tag}.'
    else:
        result = f'This Setup ({current}) is newer than the latest public release ({tag}).'
    return f'{result}\nUse Verify Install to identify your installed build.\n{RELEASES}'
