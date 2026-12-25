# Contributing to OpenGothic for Archolos

This fork focuses on The Chronicles of Myrtana: Archolos 2.0.x on Apple Silicon. Target the `archolos` branch and keep general engine fixes separate from mod-specific changes. For gameplay changes, include the game version, language, chapter and any flags needed to reproduce the issue.

## Project layout

| Path | Contents |
| --- | --- |
| `game/` | Game executable entry point for `Gothic2Notr`. |
| `common/` | Shared engine code, including gameplay, world handling, rendering, physics, audio, and UI. |
| `shader/` | GLSL shaders and shader build rules. |
| `spacer/` | `Spacer` editor, including its UI, project handling, and assets. |
| `lib/` | Dependencies, including Tempest for graphics and platform support, Bullet for physics, and ZenKit for Gothic data and Daedalus. See [`.gitmodules`](.gitmodules) for the submodule list. |

## Build and verify

Initialize dependencies in an existing checkout, then configure and build from the repository root:

```sh
git submodule update --init --recursive
./scripts/prepare-zenkit.sh
cmake -S . -B build/dev -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/dev --config RelWithDebInfo --target Gothic2Notr Spacer --parallel
```

See the [README build instructions](README.md#build-instructions) for platform prerequisites. Linux and MinGW builds also need Ninja. Run `python3 scripts/check-source.py` after staging changes.

### Standalone regression tests

Run the LeGo string and container parsing tests from the repository root with CMake 3.20 or newer and a C++20 compiler. On macOS, the suite also uses a C compiler to build the bundled miniz library and tests save validation, retries, backup rotation and slot replacement in a temporary directory. All tests use synthetic inputs and need no game files or submodules.

```sh
cmake -S tests -B build-tests
cmake --build build-tests --config Debug --parallel
ctest --test-dir build-tests -C Debug --output-on-failure --no-tests=error
```

Record what you tested in the [PR checklist](.github/pull_request_template.md). For changes to persistent state, save to a separate slot, quit the game, restart and verify the result after loading that slot.

### Pull request checks

Every pull request to `archolos` runs source and secret checks. The **CI gate** reports whether all checks required for the change passed.

- Changes confined to `README.md`, `README.upstream.md`, `CONTRIBUTING.md` and `NOTICE.md` at the repository root skip Cppcheck, sanitizers and compilation. Merging these changes also skips the Linux and Windows cache refresh.
- All other changes run Cppcheck and native builds on Linux and Windows. Cppcheck reports inherited findings and fails on new errors relative to upstream commit `baa84ec`. Each build tests LeGo string decoding and container parsing before compiling both targets.

Ubuntu and Windows builds use separate compiler caches. On Ubuntu, PRs restore cached C and C++ outputs from `archolos`. Only successful Ubuntu builds on pushes to `archolos` save the Linux cache. See **Test and build on Linux** for the elapsed time, ccache hit rate and cache size. A cache miss triggers a normal compilation.

A separate Ubuntu job runs the standalone tests with Clang AddressSanitizer and UndefinedBehaviorSanitizer. A sanitizer finding fails the CI gate. This job does not build the engine or fetch submodules.

If the gate fails, check the individual jobs and the scope in **Classify changes**. Moving a file counts as a deletion and an addition, so both paths must qualify for the documentation shortcut.

The advisory C++ review runs separately on Ubuntu. It restores the compiler cache and uses Ninja dependencies to check source files that include changed headers. It reports clang-tidy findings and clang-format 21 suggestions on changed lines in `common/`, `game/`, `spacer/` and `tests/`. Review brace placement and access labels by hand. The workflow never edits your branch or blocks the CI gate.

### Optional local Git checks

Install Python 3, pre-commit and Gitleaks (CI uses 8.30.1). On macOS, use `brew install pre-commit gitleaks`. In a trusted clone, review [the hooks](.githooks/) and enable both from the repository root.

```sh
git config --local core.hooksPath .githooks
```

This uses the hooks from the checked-out branch in place of any existing hooks for this clone and its linked worktrees. If you already use custom hooks, integrate the commands into your setup instead. To undo the setting, run `git config --local --unset core.hooksPath`.

- Before commit, pre-commit checks indexed files, scans staged changes with Gitleaks and checks whitespace.
- Before push, Git passes each ref to the push hook. It scans outgoing history with Gitleaks and checks each commit in a temporary index. For a new branch, it compares against the remote's local `archolos` tracking branch or the pinned upstream base. Fetch the remote first if history is missing.

These checks are optional. CI still scans every PR.

### Optional Apple Silicon check

For a hosted macOS build, select **Actions → Engine checks → Run workflow** and choose the branch. This runs the full matrix, including `macos-15`.

To check a reviewed PR locally, use a fresh checkout of its head commit on Apple Silicon with the macOS prerequisites installed. Run these commands from the repository root.

```sh
git rev-parse HEAD
git submodule update --init --recursive
bash scripts/prepare-zenkit.sh
bash scripts/prepare-zenkit.sh
bash scripts/ci-build.sh
```

The second preparation verifies that applying the patch again is safe. In a PR comment, label the result **Local macOS check** and include the commit SHA, macOS and compiler versions, test result, and the two architecture checks and SHA-256 hashes printed by the script. The hashes identify that build and can vary across machines. Repeat the check when the PR head changes. Keep raw logs and binaries local.

CI uses synthetic strings and builds from source without launching the game. Keep all proprietary game data and raw test reports outside the checkout.

Compilation does not require the original Gothic game files. To verify gameplay in OpenGothic, use a local Gothic installation and pass its path with `-g` if needed. See the [command-line arguments](README.md#command-line-arguments) for options such as selecting a world, loading a save, or forcing DirectX 12 on Windows.

Build the affected target and build both targets for changes to shared engine code. For behavior changes, reproduce the issue and check the fix in the relevant game or editor scenario. In the pull request, record the build and runtime checks you ran and any checks you could not run.

## Code guidelines

- Keep patches small and focused on a single bug or feature. Submit unrelated cleanup and formatting changes separately.
- Write compact, readable code. Reserve comments for deliberate quirks and workarounds, such as reproducing an original game bug for compatibility or handling a graphics driver issue. Explain why the code is needed.
- Declare data members `const` when they are initialized by the constructor and never reassigned.
- Always initialize variables of non-class types. Initialize local variables at their declaration and data members at their declaration or in the constructor initializer list.

## C++ formatting

Use [`.clang-format`](.clang-format) with clang-format 21 or newer. To preview formatting, run `clang-format --style=file path/to/file.cpp` from the repository root. Review the output and keep formatting changes within the code you edit.

- Use OpenGothic's Ratliff-style-like formatting for new and edited code. Use two spaces per indentation level. Put the opening brace on the same line as the declaration or control statement. Indent the closing brace to the same level as the block body, including for nested blocks.
- In classes, indent access labels (`public:`, `protected:`, `private:`) one level and member declarations two levels from the `class` line.
- Format groups of related variable declarations as a table. Use spaces to align variable names and, when several declarations use `=`, align the `=` signs. Apply this to local variables and data members. Keep alignment within each group.
- The formatter uses Whitesmiths indentation and skips lines containing an opening brace to preserve its placement. Check class member and method body indentation after formatting and adjust it by hand where needed.

```cpp
#include "header.h"

#include <Tempest/Widget>
#include <string>

#include "resources.h"

using namespace Tempest;

void updateViewport() {
  const int  width   = viewport.width();
  const int  height  = viewport.height();
  const bool resized = width != oldWidth || height != oldHeight;

  if(resized) {
    resize(width, height);
    }
  }
```

## Reverse engineering and original-game testing

Do not reverse-engineer the original Gothic executable or dynamicaly loaded libraries.

Do not peek into original Gothic executable or dynamicaly loaded libraries binary data.

Testing and instrumenting the original game through mods is welcome. Use zSpy, add `PrintDebug` calls to Daedalus scripts, or create a small test mod. Include reproduction steps and observations when they explain a compatibility change.

## Issues and feature requests

For Archolos reports, include the engine commit, platform, game version, steps to reproduce, and expected and actual behavior. For rendering issues, include the GPU and graphics backend. For gameplay issues, include the chapter, quest and result after a restart.

Do not attach saves, game files or raw logs. If a log helps, paste only a short excerpt with personal paths, account details and secrets removed.

The wiki also has a [feature list](https://github.com/Try/OpenGothic/wiki/Feature-list) and [Daedalus script API notes](https://github.com/Try/OpenGothic/wiki/Daedalus-scripts).
