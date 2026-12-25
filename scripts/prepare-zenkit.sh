#!/bin/sh
# Apply only to the upstream revision used by this branch.
set -eu
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root/lib/ZenKit"
patch="$root/patches/zenkit-archolos.patch"
if [ "$(git rev-parse --verify HEAD)" != ddf27decd5eeb48ec715e6e66e5f5072c51d88ee ]; then
    echo 'Expected the pinned ZenKit submodule. Check git submodule status.' >&2
    exit 1
fi
if git apply --reverse --check "$patch" >/dev/null 2>&1; then
    echo 'ZenKit compatibility patch already present.'
    exit 0
fi
git diff --quiet HEAD -- || {
    echo 'Uncommitted ZenKit changes detected. Use a fresh clone.' >&2
    exit 1
}
git apply --check "$patch"
git apply "$patch"
