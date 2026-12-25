# OpenGothic for Archolos

**Play The Chronicles of Myrtana: Archolos 2.0 on Apple Silicon.** This
experimental fork of [OpenGothic](https://github.com/Try/OpenGothic) runs
natively on macOS with Metal. The Polish edition has been tested with voice
acting, fullscreen play, a mouse and keyboard, and saves across restarts.

[Chapter 1](#chapter-1-progress) · [Chapter 2](#chapter-2-progress) · [Chapter 3](#chapter-3-progress) ·
[Platforms](#platforms) ·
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

**Save before talking to Lokvar.** In a separate test, accepting his offer
immediately started the quest and gave us the broom. Declining first and
accepting later left us without either. The checklist counts the working
route once and does not cover every dialogue branch.

In separate equipment tests, starting a conversation could reduce two
smithing hammers to one, and a weapon slot could be empty after a timed
effect expired.

## Chapter 2 progress

**49 of 52 candidate quests verified (94.2%)** across local development
builds. We checked each completed journal entry again in a fresh process.
All nine main-story and faction entries passed on at least one route.
The checklist comes from quest identifiers in the Polish GOG 2.0.1
scripts. It spans multiple saves and both factions. It measures journal
coverage. Other choices, timing, combat balance and visuals need more testing.

**With Chapter 3 follow-ups, 50 of 52 quests pass (96.2%).** Lutz appeared
in Chapter 3 and we finished SQ213. All 26 journal entries and the recipe
survived a restart. Two entries remain open. We found no quest start for
SQ205 in these scripts. The SQ220 delivery changed gold and reputation
but produced no journal entry. Both remain in the total.

- **Guard training (FMQ001)** — Falling behind the instructor could
  leave the player stuck 1.29 m above the road. On the same save, Marvin
  now lands on the road and can run again, including after a restart.
  We used assisted following to reach the next training stage. In a
  separate physics test, a waypoint above shallow water kept its height
  and a bridge above the same water still provided a landing surface.
  These checks count toward the same 49 quests.
- **The arena (SQ230)** — The first challenger now attacks and returns
  to neutral after a knockout. We verified ten wins over eleven opponents,
  23 journal entries and the axe reward after restarting. The full run used
  player protection and simulated fist hits. We also won the first bout
  using the normal fist controls with protection enabled. NPCs now check
  that a remembered enemy is still hostile before targeting them again.
- **The woodcutters (SQ203)** — After three shifts, Edgar accepted the
  letter at the city gate. Dack took it and paid 50 gold. The city permit
  stayed in the inventory. We used protection during the wolf patrol.
- **Ezekiel (SQ227)** — We used the story helper to start Chapter 2 on
  a save from SQ118. After delivery and a night of sleep, Ezekiel opened
  his shop. The ten journal entries and 22 shop listings survived a restart.
- **Nevil (SQ229)** — We recovered the package from Marco and delivered
  it to Nevil. All five journal entries, the recipe and 60 gold persisted
  after a restart. Combat used player protection and simulated spell hits.
- **Luna (SQ207)** — All three errands, nine journal entries and the
  200-gold reward survived a restart. An older save needed a one-time
  recovery of missing chest contents in the local test build.
- **Arwid and Tespi (QM202)** — Arwid walked out of the tavern twice from
  the same blocked save, once with all combat assists off. We then helped
  Tespi using player protection and simulated spell hits. All 11 journal
  entries and the 195-gold reward survived a restart. In a separate replay
  we loaded a save with Arwid unconscious. He got up at 1 HP and resumed
  the escort after another restart. Ambient conversations still played.
- **Weigar (QM201)** — Both outcomes survived separate restarts with seven
  entries each and payouts of 200 or 250 gold. We count the quest once.
- **Runar (CQ005)** — With protection and simulated spell hits, we kept
  Runar alive. The reward of 140 gold and ten scrolls persisted after loading.
- **The boat to the Haven (Q208)** — We found Hod, retrieved the package
  from Roy's chest and followed Yannick to his boat. After landing, we
  spoke with him and skipped ahead to the cave exit. Thiago's conversation
  opened Chapter 3. A restart confirmed all 15 entries and the reward.
  We used player protection and extra gear for a fire spell. One swamp
  bloodfly triggered a movement warning.
- **Ramha and Figaro (QA202)** — We survived three waves of enemies with
  player protection and simulated spell hits. Figaro followed us back to
  Ramha. All ten entries and the 200-gold payout survived a restart.
- **A light for Nayla (SQ208)** — We handed over one of our two torches.
  After a restart the quest was complete and one torch remained.

- **Merchant Guild (Q204)** — We took the oath and verified all ten journal
  entries after a restart. We had to equip the guild armor again after waking.
- **Harbor escort (Q206)** — We spared Pablo and followed him to the beach.
  He reached the scene twice after the movement fix. The fights used player
  protection and simulated spell hits. A fresh process without those aids
  confirmed 29 journal entries, the 200-gold reward and an active Q208.
- **Sewers (QM203)** — We crafted poison, treated five rat nests and
  reported back after losing contact with Baluen. A fresh process confirmed
  all five flags, six journal entries and four reward potions. We supplied
  ingredients, used player protection and moved the hero near objectives.
  The alternate route through the laboratory remains unverified.

- **Street cleaning (SQ226)** — Before citizenship we swept all nine spots.
  The completed journal and the 135-gold reward survived a restart.
- **Vineyard roof (SQ206)** — We repaired the roof both before and after
  delivering the Q207 wine crates. The repair used five quest planks and
  left weapon wood untouched. Combat used extra scrolls and player protection.
  We verified the repaired roof and 125-gold reward after a restart.
- **Guard recruitment** — All four selected quests passed (FMQ001, FMQ002,
  FMQ003 and Q203). We tested both patrol routes, the oath and the first
  day on duty.
- **The cave ambush (Q205)** — We cooked the stew, recovered the confiscated
  gear and reported back. Two restarts confirmed the journal, the sword
  and the 250-gold reward. If the recovery bag is missing from an older
  save, load a save from before the ambush.
- **The vineyard (Q207)** — We delivered two wine crates and ten grapes,
  followed Gonzalo and spoke to Thiago. The escort used player protection.
  After a restart without protection, the save opened in Chapter 3 with
  Q207 complete and all 12 journal entries intact.

In a separate companion test, Garnek rejoined Marvin after a fight at the
gate and stayed near the inn through a morning rest. A scripted farewell
still ends the escort. Companions can die in combat. If a follower has
already disappeared, try a save from before the fight.

## Chapter 3 progress

**36 of 36 quests (100%) on our Chapter 3 checklist have a verified ending.**
We tested 11 main quests, 14 side quests, five City Guard quests and six
Merchants’ Guild quests in Polish GOG 2.0.1. The checklist covers quests
with matching mission and journal identifiers in the 3xx range.

For each quest we saved, quit, loaded the save in a new process and
compared the result, journal, dialogue history, world and inventory.
The 36 checks cover 325 journal entries across separate saves.

- **Main story** — We completed the trial, spoke with Ivy and Volker
  and loaded a Chapter 4 save. Losing to Larry advanced the story.
  A tournament win and other trial outcomes still need testing.
- **Javad (Q305)** — In a separate combat test, Javad kept knocking
  Marvin out. He now completes the finishing move when the script orders
  a lethal attack. This extra outcome leaves the checklist total unchanged.
- **City Guard (QM301)** — Three crossbow hits on raised targets counted
  after a restart. We finished the quest and verified the 500 gold reward.
- **Merchants’ Guild (QA302)** — We saved during the sprint, restarted
  and reached the harbour scene. We also verified the ending and the
  300 gold reward on the route with Caramon.
- **The bonfire (QA301)** — We tested a second ending. Lighting the fire
  required a burning torch in hand. After a restart the quest had advanced
  and the inventory contained no extra torch.

These checks span development builds, including pending fixes for
[trap damage](https://github.com/Vatras/OpenGothic-Archolos/pull/32),
[dialogue cameras](https://github.com/Vatras/OpenGothic-Archolos/pull/33),
[sleep schedules](https://github.com/Vatras/OpenGothic-Archolos/pull/34),
[moving targets](https://github.com/Vatras/OpenGothic-Archolos/pull/35),
[sprint animations](https://github.com/Vatras/OpenGothic-Archolos/pull/36)
and [held torches](https://github.com/Vatras/OpenGothic-Archolos/pull/37).
Some runs use travel shortcuts, dialogue skipping,
extra supplies, player protection or simulated hits. Other branches,
world events and a complete unassisted playthrough remain unverified.

## Platforms

| Platform | Status |
| --- | --- |
| macOS · M1 Pro | Tested with a native ARM64 build and Metal |
| macOS · other Apple Silicon Macs | Expected to work with the same ARM64 build instructions. Testing on other chips is welcome. |
| Linux | May work with Vulkan, as supported by upstream. Untested with Archolos on this fork. |

The focus is Archolos 2.0.x. For the original Gothic II campaign, start with
[upstream OpenGothic](https://github.com/Try/OpenGothic). Use separate save
directories. Compatibility with original game saves is unverified.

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
