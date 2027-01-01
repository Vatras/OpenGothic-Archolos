# OpenGothic for Archolos

**Play The Chronicles of Myrtana: Archolos 2.0 on Apple Silicon.** This
experimental fork of [OpenGothic](https://github.com/Try/OpenGothic) runs
natively on macOS with Metal. The Polish edition has been tested with voice
acting, fullscreen play, a mouse and keyboard, and saves across restarts.

[Test progress](#test-progress) · [Platforms](#platforms) ·
[Build on macOS](#build-instructions) · [Launch](#command-line-arguments)

> **Before you start**
>
> Bring your own legally obtained copies of Gothic II: Night of the Raven
> and Archolos. This repository provides engine source. You supply the game
> files, including scripts, textures and voice recordings. Keep backups and
> rotate save slots while testing.

## Test progress

**199 of 202 quests (98.5%)** and **50 of 66 gameplay checks (75.8%)** passed
on our expanded checklist. We tested the Polish GOG release **2.0.1 (96192)**
across multiple builds on Apple Silicon and Linux.

We count each quest once after verifying one outcome. Routes use separate
saves. One main quest started at a StoryHelper checkpoint.
Some tests used travel shortcuts, extra supplies, damage protection or
simulated hits. A 100% row can still have untested choices.

| Quest group | Verified | Coverage |
| --- | ---: | ---: |
| Main story | 47 / 47 | 100% |
| Side quests | 100 / 101 | 99% |
| City Guard | 13 / 13 | 100% |
| Araxos Guild | 13 / 13 | 100% |
| Mage path | 2 / 4 | 50% |
| Apprenticeships | 10 / 10 | 100% |
| Other quest lines | 14 / 14 | 100% |

<details>
<summary>Faction routes, professions and chapter totals</summary>

The City Guard checks cover 3 recruitment tasks and 10 assignments.
Araxos covers 4 recruitment tasks and 9 assignments. The story quests
where you join a faction count only under the main story. Other quest
lines include 6 city quests, 7 royal quests and one additional quest
from the expanded checklist.

| Apprenticeship | Verified quests |
| --- | ---: |
| Alchemy | 2 / 2 |
| Blacksmithing | 2 / 2 |
| Bow making | 2 / 2 |
| Butchery | 2 / 2 |
| Locksmithing | 2 / 2 |

We checked a second apprenticeship separately. These counts do not cover
every pairing of masters or every recipe.

**Original chapter checklist** · Quests only. The expanded list adds
4 mage quests, 10 apprenticeship quests and 1 other quest. We keep each
quest in its original chapter even if we finished it later.

| Chapter | Main story | Other quests | All quests |
| --- | ---: | ---: | ---: |
| 1 | 8 / 8 | 25 / 25 | 33 / 33 |
| 2 | 9 / 9 | 42 / 43 | 51 / 52 |
| 3 | 11 / 11 | 25 / 25 | 36 / 36 |
| 4 | 7 / 7 | 33 / 33 | 40 / 40 |
| 5 | 9 / 9 | 14 / 14 | 23 / 23 |
| 6 | 3 / 3 | — | 3 / 3 |

On the original checklist, **225 of 227 checks passed (99.1%)**. That covers
186 of 187 quests and 39 of 40 gameplay checks. We previously included all
40 gameplay checks in Chapter 1. The expanded checklist includes all
227 original checks and 41 more, for **249 of 268 (92.9%)** overall.

</details>

<details>
<summary>All 66 gameplay checks · 50 passed, 16 still open</summary>

Each entry below is one test scenario. An open check can mean a partial
result, a missing visual check or a test we have yet to run.

| Area | Passed | Verified scenarios | Still open |
| --- | ---: | --- | --- |
| Combat | 8 / 8 | Scavenger in melee · Wolf pack · Shoreline encounter · Flying enemy · Human duel · Bow hit and ammo use · Melee combos · Two-handed damage | — |
| Magic and books | 3 / 7 | Combat spell and mana cost · Stun and recovery · Rapid spell hits | Reading and rereading books · Learning magic circles · Debuff expiry · Summons after loading |
| NPC behaviour | 6 / 6 | Night routines · Theft response · Trespassing warning · Monsters fighting each other · NPC conversations · Drawing a weapon near NPCs | — |
| Events and travel | 5 / 6 | Road encounter · One-time event after loading · Notice boards · Bounty rewards · Paid boat travel | Return trip by paid transport |
| Crafting | 6 / 7 | Sword forging · Alchemy · Cooking from a recipe · Bow crafting · Crossbow crafting · Ammo conversion | Weapon sharpening |
| Gathering | 5 / 5 | Ore mining · Trophy processing · Fishing · Plant gathering · Digging | — |
| Interaction and trade | 8 / 8 | Keyed doors · Sleep and waking · Lockpicking · Chest looting · Buying and selling · Training with gold and learning points · Pickpocketing · Second apprenticeship and sales | — |
| Saves and world changes | 9 / 9 | Death and reload · Quicksave and quickload · Chapter change · NPCs after returning from a mine · Collision across worlds · Timers and inventory · Reload while travelling · Save between combat waves · Reload during an event countdown | — |
| Legendary equipment | 0 / 1 | — | Obtaining, using and reloading an item |
| Home and appearance | 0 / 5 | — | Home storage · Home workshop · Home decoration · Gardening · Barber |
| Minigames | 0 / 4 | — | Cups · Cards · Arm wrestling · Tic-tac-toe |

For example, tic-tac-toe accepts moves and clears the board for a
rematch. We still need to check the on-screen preview. Dismissing a
summoned creature works in our Linux tests. Keeping a summon through a
restart is a separate check.

</details>

<details>
<summary>How we verify results and what still needs testing</summary>

**Quests and saves.** For most quests we check the journal after saving,
quitting and restarting. Two side quests have no separate completion
entry, so we checked their rewards and script state after reloading.
Two Chapter 1 checks passed later in the campaign.

**End of the game.** Chapter 6 has no final save opportunity. We checked
the first quest through the start of the next one. For the other two,
we traced narration, on-screen text and the return to the menu. We still
need to verify the normal entry into the route reached through StoryHelper.
We checked audio playback and subtitle rendering on an M1 Pro with a
silent audio driver. That test could not verify speaker output.

**Combat and movement.** We checked archers finding a clear shot, drawing
a weapon after a hit and continuing an escort. In test saves, opponents
resumed fighting after sidestepping obstacles. Those saves lacked script
timers. A separate conversation test used a shortened fight. Full duels
under normal play conditions still need testing.

**World interactions.** After a restart we could walk through an open
door without a key, pass through a restored opening and use a portal
without immediately returning. We checked one route out of water and
two scripted returns to dry land. A companion crossing and picking up
an item on a moving object remain open.

**Equipment and magic.** We checked spell selection on keys 0, 9 and 4
after restarting. Using a scroll left the matching rune intact. Light
survived a restart without charging mana twice. An arena restriction
blocked the backpack until recovery. Removing a mana ring left an
eligible weapon equipped.

**Interface and timing.** We checked journal tabs, single and repeated
purchases, paused and accelerated clocks, and automatic and manual exits
from the credits. Scripts could read HUD visibility and update the
mana bar. Companion bars still need a visual check.

These regression checks help us track fixes. They do not add extra points
for quests or mechanics already counted.

</details>

**Save tip.** Rotate several manual saves. Save before important decisions
and check the journal afterwards. Some dialogue choices failed to start
a quest on a second attempt. Check your equipment when timed effects expire.

## Platforms

| Platform | Status |
| --- | --- |
| macOS · M1 Pro | Tested with a native ARM64 build and Metal |
| macOS · other Apple Silicon Macs | Expected to work with the same ARM64 build instructions. Testing on other chips is welcome. |
| Linux x86-64 | Experimental. Early gameplay tested with Mesa Vulkan. Full campaign verification is still open. |

The focus is Archolos 2.0.x. For the original Gothic II campaign, start with
[upstream OpenGothic](https://github.com/Try/OpenGothic). Use separate save
directories. Compatibility with original game saves is unverified.

### Linux and Mesa Vulkan

**Keep a separate copy of your saves before testing a new build.** In a
Chapter 4 test with GCC 13, an older build opened a save but lost all
eight recurring script timers on the next save. The new file still
passed its archive checks. This build fixes the order of arguments
passed to script callbacks. It cannot reconstruct missing timers.
If you encounter this issue, return to a copy made before the loss.
The Chapter 4 count above includes earlier checks on macOS.

The [Linux CI setup](.github/actions/linux-build/action.yml) lists the build
dependencies and Vulkan headers. Run `./scripts/prepare-zenkit.sh` after
initializing the submodules. In the [launch example](#command-line-arguments),
set `ENGINE` to the absolute path of the Linux executable and use a separate
save directory such as `STATE="${XDG_STATE_HOME:-$HOME/.local/state}/opengothic-archolos"`.

If the menu and game both run unusually slowly on Mesa, try changing
[presentation mode](https://docs.mesa3d.org/envvars.html#envvar-MESA_VK_WSI_PRESENT_MODE)
for one launch. Replace only the command that starts the game inside the example.

```sh
MESA_VK_WSI_PRESENT_MODE=immediate "$ENGINE" -g "$GAME" -game:TheChroniclesOfMyrtana.ini -bl 0
```

Compare the same scene with and without the override. Immediate presentation
can cause screen tearing. Remove the prefix to restore the driver default.

## Temporary defense bonuses

Archolos can now apply temporary defense bonuses to NPC protection values.
When loading an older save with one of these effects active, the engine keeps
the previous behavior for that session. This prevents a penalty when an
uncredited bonus expires. Wait until **all** temporary defense bonuses
have expired, including those on other NPCs. Save in a new slot and reload
to enable the fix.

**Keep separate saves for different builds.** An older build can lose the
marker that tracks credited bonuses and leave protection permanently higher
after the timer expires. If you switch back, use a backup from that build.

## Optional save history on macOS and Linux

Set `ARCHOLOS_SAVE_HISTORY=1` when launching the game to keep up to 12
previous quicksaves and three previous saves per manual slot. Unset the
variable to disable history. Any value, including `0`, enables it.

The engine validates each new save before replacing the slot. The working
directory must support hard links and, on Linux, directory locking. Use
a separate working directory for each running game. On Linux, if the
game stops between replacing a slot and publishing its backup, check
`save-history/` for a `.link` file with the previous save.

To restore a save, quit the game, keep
a separate copy of the current slot, then copy the desired file from
`save-history/` back to its original name (for example, `save_slot_0.sav`).
Choose by modification time. The numbers on the `.bak` files are reused.

## Recovering missing items in older saves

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
Do not attach saves, game files or raw logs. Share only a short log excerpt
with personal paths, account details and secrets removed.

## Credits and contributions

This is an independent community project, unaffiliated with the developers
or publishers of Gothic and Archolos.

See [component credits](NOTICE.md), the [MIT license](LICENSE),
[upstream documentation](README.upstream.md) and
[contributor guidelines](CONTRIBUTING.md). Please separate general engine
fixes from mod-specific behavior and include a focused regression test.
Keep this README spoiler-free. Update the table when coverage changes and
put quest names, outcomes and reproduction steps in a clearly marked
spoiler section of the pull request.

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
