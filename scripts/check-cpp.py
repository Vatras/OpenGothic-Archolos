"""Report upstream diagnostics and fail on new Cppcheck errors in the fork."""
import os
import subprocess
import sys
import xml.etree.ElementTree as ET
from collections import Counter
from pathlib import Path


def scan(root):
    paths = ['common', 'game', 'spacer']
    if (root / 'tests').is_dir():
        paths.append('tests')
    result = subprocess.run(
        ['cppcheck', '--std=c++20', '--quiet', '--xml', '--xml-version=2',
         '-j', '4', *paths],
        cwd=root, stderr=subprocess.PIPE, check=True)
    for error in ET.fromstring(result.stderr).findall('./errors/error'):
        if error.get('severity') != 'error':
            continue
        location = error.find('location')
        if location is None:
            raise RuntimeError(error.get('msg'))
        path = location.get('file')
        line = int(location.get('line'))
        # Match the source text so an unrelated line insertion does not count
        # as a new error. Count duplicates separately.
        source = (root / path).read_bytes().splitlines()[line - 1].strip()
        key = path, error.get('id'), error.get('msg'), source
        yield key, line


def escape(value):
    return value.replace('%', '%25').replace('\r', '%0D').replace('\n', '%0A')


def annotation(path, line, code, message):
    file = escape(path).replace(':', '%3A').replace(',', '%2C')
    detail = escape(f'[{code}] {message}')
    return f'::error file={file},line={line}::{detail}'


def main():
    actions = os.environ.get('GITHUB_ACTIONS') == 'true'
    base = Counter(key for key, _ in scan(Path(sys.argv[1])))
    added = inherited = 0
    for key, line in scan(Path.cwd()):
        path, code, message, _ = key
        if base[key]:
            base[key] -= 1
            inherited += 1
            level = 'upstream'
        else:
            added += 1
            level = 'new'
        if actions and level == 'new':
            print(annotation(path, line, code, message))
        elif not actions:
            print(f'{level} {path}:{line} [{code}] {message}')
    print(f'{added} new, {inherited} inherited, {sum(base.values())} resolved')
    return int(added > 0)


if __name__ == '__main__':
    sys.exit(main())
