"""Check the Git index, including files added with git add --force."""
from pathlib import Path
import os
import re
import subprocess

os.chdir(Path(__file__).resolve().parents[1])


def git(*args):
    return subprocess.check_output(["git", *args])


blocked = set(git("ls-files", "-ci", "--exclude-per-directory=.gitignore", "-z").split(b"\0"))
blocked.discard(b"")
paths = git("ls-files", "--stage", "-z").split(b"\0")
checked = 0
for record in paths:
    if not record:
        continue
    info, name = record.split(b"\t", 1)
    mode, oid, stage = info.split()
    if mode == b'160000':
        continue
    checked += 1
    path = os.fsdecode(name)
    if stage != b'0' or mode not in (b'100644', b'100755'):
        blocked.add(name)
        continue
    if re.search(r'(?i)(^|/)(?:_work|saves?\d*|modvdf|save-history|gog games)(/|$)', path):
        blocked.add(name)
    if re.search(r'(?i)(?:^|/)(?:goggame-.*|setup_.*|save_slot_.*|id_rsa|id_ed25519)$', path):
        blocked.add(name)
    # Retain upstream editor icons and artwork. Review new binary formats explicitly.
    if path in ('icon.ico', 'icon.xcf', 'scr0.png') or (path.startswith('spacer/assets/') and path.endswith('.png')):
        continue
    body = git('cat-file', 'blob', oid)
    if b'\x00' in body or re.search(rb'(?i)(?:/(?:Users|home)/|[A-Z]:[\\/]Users[\\/])[^/\\\s]+[/\\]', body):
        blocked.add(name)

if blocked:
    for name in sorted(blocked):
        print('Review tracked file', repr(os.fsdecode(name)))
    raise SystemExit(1)
print(f'Checked {checked} tracked files for game data, local paths and unexpected binary formats.')
