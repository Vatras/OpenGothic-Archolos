"""Check the Git index, including files added with git add --force."""
import hashlib
import os
import re
import subprocess
from pathlib import Path

os.chdir(Path(__file__).resolve().parents[1])


def git(*args):
    return subprocess.check_output(["git", *args])


blocked = set(git("ls-files", "-ci", "--exclude-per-directory=.gitignore", "-z").split(b"\0"))
blocked.discard(b"")
paths = git("ls-files", "--stage", "-z").split(b"\0")
blobs = []
artwork = []
dependencies = []
checked = 0
for record in paths:
    if not record:
        continue
    info, name = record.split(b"\t", 1)
    mode, oid, stage = info.split()
    if stage != b'0':
        blocked.add(name)
        continue
    entry = name + b'\0' + oid + b'\n'
    if mode == b'160000' or name == b'.gitmodules':
        dependencies.append(entry)
    if mode == b'160000':
        continue
    checked += 1
    path = os.fsdecode(name)
    if mode not in (b'100644', b'100755'):
        blocked.add(name)
        continue
    if re.search(r'(?i)(^|/)(?:_work|saves?\d*|modvdf|save-history|gog games)(/|$)', path):
        blocked.add(name)
    if re.search(r'(?i)(?:^|/)(?:goggame-.*|setup_.*|save_slot_.*|id_rsa|id_ed25519)$', path):
        blocked.add(name)
    # Retain upstream editor icons and artwork. Review new binary formats explicitly.
    if path in ('icon.ico', 'icon.xcf', 'scr0.png') or (path.startswith('spacer/assets/') and path.endswith('.png')):
        artwork.append(entry)
        continue
    blobs.append((name, oid))

# Read one response per request to bound memory and avoid filling either pipe.
with subprocess.Popen(['git', 'cat-file', '--batch'], stdin=subprocess.PIPE, stdout=subprocess.PIPE) as batch:
    for name, oid in blobs:
        batch.stdin.write(oid + b'\n')
        batch.stdin.flush()
        header = batch.stdout.readline().split()
        if len(header) != 3 or header[:2] != [oid, b'blob'] or not header[2].isdigit():
            raise SystemExit(f'Cannot read indexed blob for {name!r}')
        size = int(header[2])
        body = batch.stdout.read(size)
        if len(body) != size or batch.stdout.read(1) != b'\n':
            raise SystemExit(f'Incomplete indexed blob for {name!r}')
        if b'\x00' in body or re.search(rb'(?i)(?:/(?:Users|home)/|[A-Z]:[\\/]Users[\\/])[^/\\\s]+[/\\]', body):
            blocked.add(name)
if batch.returncode:
    raise SystemExit('git cat-file --batch failed')

# Pin the reviewed paths and Git blob/commit IDs from OpenGothic baa84ec.
# This also works in a shallow CI checkout. Review any change before repinning.
for label, entries, expected in (
    (b'upstream artwork', artwork, 'a92e7ede9aeef86f358e86aeb98595206045fd8aa7022052afc08633bbe05a6d'),
    (b'submodule sources and revisions', dependencies, '8dc15b9b540962fb65d903a6b3e2558ebf8944f7a512c0495d003a12ab19177b'),
):
    if hashlib.sha256(b''.join(sorted(entries))).hexdigest() != expected:
        blocked.add(label)

if blocked:
    for name in sorted(blocked):
        print('Review tracked file', repr(os.fsdecode(name)))
    raise SystemExit(1)
print(f'Checked {checked} tracked files for game data, local paths and unexpected binary formats.')
