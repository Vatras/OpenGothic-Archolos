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

**225 of 227 checks passed (99.1%)** across builds. These include
186 quests and 39 gameplay mechanics.

We test the Polish GOG release **2.0.1 (96192)** on an M1 Pro. The table
combines results from several builds. We repeat affected tests when the
engine changes.

| Chapter | Verified | Coverage | What we checked |
| --- | ---: | ---: | --- |
| 1 | 72 / 73 | 98.6% | Quests and gameplay mechanics |
| 2 | 51 / 52 | 98.1% | Quest endings |
| 3 | 36 / 36 | 100% | Quest endings |
| 4 | 40 / 40 | 100% | Quest endings |
| 5 | 23 / 23 | 100% | All 9 main quests and 14 side quests |
| 6 | 3 / 3 | 100% | All three quests, including one tested from a StoryHelper checkpoint |

The Credits menu displays both staff rolls. On a macOS test build, we
checked automatic playback with an accelerated credits clock and skipped
each roll separately with Esc.

A Chapter 4 test on Linux confirmed that the game now records moves
in tic-tac-toe. The opponent responded, the board cleared between games,
and saving worked after a rematch. The chapter totals are unchanged.

In Chapter 5 on macOS, we checked that an open door stayed open through
sleep, a save and a restart. We could still walk through without a key.

A Linux test build let the player swim onto a previously blocked ramp.
We have tested one shoreline so far. Two scripted returns to dry land
also left the player able to walk again after diving.

The checks include all 47 main quest scenarios. One starts from a StoryHelper checkpoint.
We also test how the engine handles long queues of repeated NPC routine
requests when loading older saves. These checks do not add quest credit.
In a Linux test build, dismissing two types of summoned creatures no
longer crashed the game. Persistence of summons still needs testing.
We also confirmed on Linux that scripts can read the HUD visibility flag.
The appearance of companion bars still needs a visual check.

On Apple Silicon, script writes during screen fades reached the simulated
mana bar views without the null pointer accesses seen before the fix.
This test checked memory access only.

On Linux we also checked that the active spell survives a restart on
keys 0, 9 and 4, and that a spent scroll leaves no active selection.
With a rune and a scroll for the same spell on different keys, choosing
the scroll consumed one scroll and kept the rune.

On Apple Silicon, we checked the Light spell before and after restarting
the game. The room stayed lit, the scroll stayed consumed and the mana
cost was charged once.

When trading, tap Enter to buy one item at a time. Hold it down to buy
larger quantities. Releasing the key resets the quantity for the next press.

**How to read these numbers.** Chapter 1 had 70 of 73 checks confirmed
within the chapter. Two more passed later. Chapter 2 has 50 endings verified through the
journal and one through script state. The Chapter 4 total includes quests
we finished in Chapter 5. We also verified that a transformation
spell preserves what the player learned in earlier conversations.
A Linux test also confirmed that a scripted conversation could start
beyond the usual 20 metre interaction range.
On Linux a targeted spell hit an obstacle that lacked the requested
attachment point. The path stayed open after a save and restart.

Our Chapter 4 regression tests cover an archer finding a clear shot
around a wall, drawing a weapon after a hit and continuing an escort
after intercepting a shot aimed at the player. These scenarios belong
to a quest already counted in the Chapter 4 total above. We also verified that
scripts can speed up the game clock during a night patrol. The next
day and patrol progress survived a restart. In another scene, the clock
stayed paused after a restart while we walked and talked to an NPC.

In a Linux test, a script restored a passage after a restart. We verified
that the visible opening and the collision shape both let the player through.
A separate test confirmed the position of an item on a moving object
after a restart. Picking it up still needs an in-game check.

We also test saving immediately after a world transition and loading that
save in a new process. In Chapter 1 we checked that journal tabs stay
out of the way while reading an entry and return when it closes. All six
Linux display checks passed with the fix. These checks leave the quest
counts unchanged. We also verified that scripts read the virtual screen
size as 800 × 600 pixels after a restart.

A Linux test build restored saving after two table games. In eight
tic-tac-toe checks, moving the selection started and cleared the preview
on the correct board. We still need to verify the on-screen result and
play each game from start to finish.

For Chapters 2–5 we count a quest once after confirming an ending and
checking the journal after a restart. Two side quests, one in Chapter 2
and one in Chapter 4, have no separate completion entry. For these we
verified the reward and the resulting script state after reloading.

Chapter 6 ends without an opportunity to save. For the first quest, we
verified that the game marked it complete and started the next quest.
For each final quest, we traced the scripted lines, epilogue images and
return to the menu. We used StoryHelper to reach one route and have yet
to verify its entry conditions through normal play.

On that route the game requested ten lines of narration, but the
engine skipped all ten because it treated them as distant speech.
The epilogue now plays the narrator through the dialogue audio device.
On an M1 Pro we confirmed playback and subtitle rendering for all ten
lines using OpenAL's null driver and Metal frame comparisons. This test
did not check speaker output. Chapter 6 coverage remains **3/3**.

We also tested a late fight where an opponent could keep targeting a
protected character.
In a test build we verified the switch to the player and the conversation
after a knockout. We shortened the fight for the conversation test.
Two fights that stalled behind obstacles resumed after the sidestep
fix. We also reproduced a stall on stairs with the fighters 29 cm
apart in height. Allowing a 30 cm difference let one fighter step
sideways on level ground and resume the fight. These diagnostic saves
lacked script timers. In a separate C++ test, an NPC could sidestep
again after leaving combat and facing the same opponent a second time.
Full duels under normal play conditions are still pending.

In two Mac tests, a scripted exit closed an open dialog or inventory
before unloading the world. In both cases we loaded a save from the
main menu, moved and saved again. These checks used a test build
and leave the Chapter 6 count unchanged.

In a separate equipment check, removing a mana ring used to unequip a
pickaxe even with enough strength to wield it. The pickaxe now stays
equipped after removing the ring and belt, saving and restarting.

Spell projectiles now use the damage set by scripts before applying
the target's protection. In a controlled test, a script raised the damage
from 80 to 130. With 15 protection, the engine calculated 115 instead of 65.

In a Chapter 2 arena test, the backpack now stays closed when the script
locks it during a fight. Pressing Tab opens it again after recovery.
This equipment check adds no quest credit.

We use separate saves for different routes. Some tests use travel
shortcuts, extra supplies, damage protection or simulated hits. In Chapter 5, we repeated a section
where a shortcut had skipped a switch. Using normal controls, we activated
the switch, restarted the game and walked through the gate. We still need
to check the later crossing by a companion on that same route.

The Chapter 5 count remains **23/23**. Retesting one of those quests
revealed a portal that immediately sent the player back. With the fix,
the same movement took the player through the portal once. We also found
a fight where an ally kept aiming below a zombie’s feet. After correcting
the collision bounds, the ally could land hits again.

Even at 100%, other choices, optional events and uninterrupted
playthroughs still need testing.

We also tested a recipe that accepts any vegetable. After a restart, the
game recognized a carrot, used it for one serving and kept the reusable
salt. We used a chapter shortcut for this check, so it adds no quest to
the table.

**Save tip.** Keep several manual saves. We have seen some dialogue choices
fail to start a quest on a second attempt. Save before important decisions
and check your journal afterwards. Check your equipment after timed effects
expire, too.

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
