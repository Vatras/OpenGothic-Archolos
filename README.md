# OpenGothic-Archolos

Experimental compatibility work for **The Chronicles of Myrtana: Archolos** on the
[OpenGothic](https://github.com/Try/OpenGothic) engine. This independent fork is
unaffiliated with the developers or publishers of Gothic and Archolos.

Bring your own legally obtained Gothic II: Night of the Raven and Archolos files.
This repository contains engine source and build instructions. It does not
supply an installer, game scripts, voice recordings, assets or saved games.

## Status

The development setup uses an Apple M1 Pro, macOS, Metal and the Polish GOG
offline release of Archolos 2.0.1 (96192). Testing has focused on selected
Chapter 1 scenarios, including dialogue with multiple speakers, crafting,
combat, timed effects and saving across restarts. Some tests used prepared
inventory and shortened travel. A complete campaign, later chapters, other
languages and other operating systems remain unverified.

Keep separate backups. Two equipped-tool scenarios still need investigation.
A dialogue can reduce a stack of two smithing hammers to one. The weapon slot
can also become empty after a timed effect expires. Do not rely on a single
save slot. Compatibility with saves from the original engine is unverified.

## Build instructions

On an Apple Silicon Mac with Xcode Command Line Tools and Homebrew, open the
root of a fresh clone of this branch and run

```sh
brew install cmake glslang
git submodule update --init --recursive
./scripts/prepare-zenkit.sh
cmake -S . -B build-mac -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DCMAKE_CXX_FLAGS="-Wno-error=nonnull"
cmake --build build-mac --target Gothic2Notr --parallel 6
```

The preparation script applies a tracked compatibility patch to the pinned
upstream ZenKit revision. It is safe to repeat and leaves local modifications
in that submodule. Do not commit the modified submodule pointer. A source
archive without Git metadata cannot initialize the submodules.

## Command-line arguments

Start from the repository root. Set GAME to the root of your installed game,
outside the checkout. It should contain Data, System and _work. The example
uses an isolated working directory for settings and saves.

```sh
GAME="/absolute/path/to/your/installed/game"
ENGINE="$PWD/build-mac/opengothic/Gothic2Notr"
STATE="$HOME/Library/Application Support/OpenGothic-Archolos"
(
  set -eu
  test -x "$ENGINE"
  test -f "$GAME/System/TheChroniclesOfMyrtana.ini"
  test -s "$GAME/_work/Data/Scripts/_compiled/GOTHIC.DAT"
  mkdir -p "$STATE"
  cd "$STATE"
  export ARCHOLOS_SAVE_HISTORY=1 ARCHOLOS_DAMAGE_HOOKS=1
  "$ENGINE" -g "$GAME" -game:TheChroniclesOfMyrtana.ini -bl 0
)
```

The example disables bindless rendering for the M1 Pro test configuration.
Keep in-game language files in your installation. Report the game version,
engine revision, platform, chapter and steps to reproduce in English.
Remove private paths and credentials from logs. Do not attach game files.

## Credits and contributions

See [component credits](NOTICE.md), the [MIT license](LICENSE),
[upstream documentation](README.upstream.md) and
[contributor guidelines](CONTRIBUTING.md). Please separate general engine
fixes from mod-specific behavior and include a focused regression test.

## Before publishing

Run `python3 scripts/check-source.py` after staging. It checks paths and
binary formats in the Git index. Run a separate secret scan on all new
commits. For example, with Gitleaks installed, review the result of

```sh
gitleaks git --redact --log-opts='baa84ecf9faa069b89453da383d89997753433c0..HEAD' .
```

A full directory scan with Gitleaks 8.30.1 reported one match in the pixel
data of the upstream GIMP file `icon.xcf` (Git blob
`fd02ceee2a3b7e7617b4360318108c86e83fd291`). Recheck any changes to that file.
