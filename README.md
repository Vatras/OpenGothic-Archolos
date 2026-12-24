# OpenGothic for Archolos

**Play The Chronicles of Myrtana: Archolos 2.0 on Apple Silicon.** This
experimental fork of [OpenGothic](https://github.com/Try/OpenGothic) runs
natively on macOS with Metal. The Polish edition has been tested with voice
acting, fullscreen play, a mouse and keyboard, and saves across restarts.

[Chapter 1](#chapter-1-progress) · [Chapter 2](#chapter-2-progress) · [Platforms](#platforms) ·
[Build on macOS](#build-instructions) · [Launch](#command-line-arguments)

> **Before you start**
>
> Bring your own legally obtained copies of Gothic II: Night of the Raven
> and Archolos. This repository provides engine source. You supply the game
> files, including scripts, textures and voice recordings. Keep backups and
> rotate save slots while testing.

## Chapter 1 progress

**70 of 73 checks confirmed (96%)** across development builds using the
Polish GOG offline release **2.0.1 (96192)**. The checklist follows Marvin
from the opening conversation aboard ship through quests around Silbach.
It also tests whether a newly forged sword stays in your inventory after a
restart and whether a temporary strength boost still wears off.

| What we tested | Confirmed |
| --- | ---: |
| Main and side quest scenarios | 31 / 33 |
| Combat and creatures | 8 / 8 |
| World events outside quests | 8 / 8 |
| Crafting and gathering | 7 / 8 |
| Interactions with objects | 8 / 8 |
| Saves and travel between worlds | 8 / 8 |

Each check counts once, even when we tested several choices. The percentage
applies only to this checklist. Some quest tests used prepared equipment,
travel shortcuts or damage protection. Fights with damage protection or
forced hits earned no combat credit.

**With Chapter 2 follow-ups, 72 of 73 checks pass (98.6%).** Two quests
on the original list, SQ112 and SQ116, need Chapter 2 to finish. Both
passed there, bringing the quest row to 33/33 across the two chapters.
The sharpening wheel is the remaining open check.

In separate equipment tests, starting a conversation could reduce two
smithing hammers to one, and a weapon slot could be empty after a timed
effect expired.

## Chapter 2 progress

**Guard recruitment passed 4 of 4 selected quests (100% of this route).**
We tested FMQ001, FMQ002, FMQ003 and Q203, including two patrol routes,
the oath and the first day on duty. The next investigation (Q205) is in
progress. After the cave ambush and the conversation with Salvi, a fresh
process restored the ninth journal entry, the sword and the gold.

These results cover one faction path. We do not yet have a percentage for
all of Chapter 2. Later chapters and a complete campaign remain unverified.

**Chapter 2 progress** — We verified 11 of 52 candidate quests (21.2%)
across development builds, including 5 of 9 main-story and faction
entries. The checklist covers both factions and may change as testing
continues.

In the guard route through Q205, we recovered the confiscated equipment,
reported back and restarted the game. The sword, the 250-gold reward
and the next active quest were all present. We used travel shortcuts
and skipped dialogue audio. This test also used the container fix in
[#4](https://github.com/Vatras/OpenGothic-Archolos/pull/4). If the bag
is missing from an older save, load a save from before the ambush.

## Platforms

| Platform | Status |
| --- | --- |
| macOS · M1 Pro | Tested with a native ARM64 build and Metal |
| macOS · other Apple Silicon Macs | Expected to work with the same ARM64 build instructions. Testing on other chips is welcome. |
| Linux | May work with Vulkan, as supported by upstream. Untested with Archolos on this fork. |

The focus is Archolos 2.0.x. For the original Gothic II campaign, start with
[upstream OpenGothic](https://github.com/Try/OpenGothic). Use separate save
directories. Compatibility with original game saves is unverified.

## Chapter 2 checklist and container recovery

**10 of 52 candidate quests confirmed (19%)** across local development
builds, including 4 of 9 entries in the Q2xx group. The list uses quest
identifiers from the Polish 2.0.1 scripts and includes both faction paths.
It is a working estimate. Q205 remains in progress. In the cave, we
recovered the missing ingredients, cooked the stew and verified that
looted supplies stayed out of their containers after restarting.

New worlds read item names with spaces around them correctly. Older
builds skipped some of those entries. To recover them, back up your saves
and start the game on a copy with `ARCHOLOS_REPAIR_CONTAINERS=1` in the
environment. Save to a new slot and restart normally. The recovery applies
to **all affected containers in each loaded world**, including areas
outside the current quest. A marker in the new save prevents a second
recovery in that world. Leave the option off for saves from other forks
or worlds that have already been repaired by other tools.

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

This is an independent community project, unaffiliated with the developers
or publishers of Gothic and Archolos.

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
