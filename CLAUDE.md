# VSX-8: notes for Claude sessions

README.md covers building and testing. This file holds the working rules that README does not.

## Two development machines

Work happens on either of two machines; neither is the only build machine.

- **Linux (primary):** a Manjaro host. Everything builds and runs in the Ubuntu 24.04 image `vsx8-u24` (`tools/dev/Dockerfile`), never with the host's own toolchain. Build the image once with `tools/dev/docker.sh build`, and rebuild it after a change to `tools/dev/` or `tools/ci/linux_deps.sh`. Prefix any command with `tools/dev/docker.sh`. The image runs as the host user and starts Xvfb, so no display wrapper is needed.
- **macOS (arm64):** native toolchain, as in README "Prerequisites".

Switch machines only through pushed branches: commit and push before leaving one machine, then pull on the other. `build*/` directories, `ui/node_modules` and `tools/pluginval/` are per machine and never committed.

## The gate

Before a pull request into `develop`, the whole local gate must pass:

- macOS: `tools/gate.sh`
- Linux: `tools/dev/docker.sh tools/gate.sh`

It prints a summary and writes one log per step to `build-gate-logs/`. It takes about 10 minutes on the Linux machine (D-072). Single tests while editing: `build/tests/vsx8_tests "<name pattern>"` (on Linux, through `tools/dev/docker.sh`).

What only one machine checks:

- AU pluginval and the `darwin` Playwright screenshots run only on macOS.
- The `linux` screenshots and the Ubuntu build run only on Linux.

A change that alters the UI's look needs the other platform's screenshots too. Update them on the other machine, or let CI on the pull request into `main` catch it.

Goldens (AC-E1.3) are bit-exact hashes and agree across both machines and WASM, so either machine may regenerate them. In `core/`, use the `fm::` functions (`core/jp/mathfn.h`), never `std::pow`, `std::exp` or `std::log`, or the platforms drift apart.

CI runs the full matrix (macOS, Windows, Ubuntu, WASM) only on pull requests into `main`, or by hand: `gh workflow run ci.yml --ref develop`.

## Issues and pull requests

- Step issues are self-contained, one concern each, and executed by one subagent per issue. Tracking issues say how to run them.
- A step's gate section is "run the gate" (above), not a list of commands for one OS.
- Pull requests go into `develop`. Nothing goes into `main` and nothing is tagged until the owner says go.
- The repository's default branch is `main` (protected: pull request, all six CI jobs green, linear history; admins included), so always open pull requests with `gh pr create --base develop`.
- Every pull request is squash-merged (`gh pr merge <PR> --squash`), also where an older issue says `--merge`.
- A release is a pull request from `develop` into `main` (`gh pr create --base main --head develop`), opened only when nothing else is open into `develop`, and squash-merged once CI is green. The Release workflow then cuts `develop` again from the released commit (D-100). On each machine afterwards: `git fetch --prune && git checkout -B develop origin/develop` (not `git pull`).
- Append each decision to `DECISIONS.md` as the next free `## D-0NN`.
- `CHANGELOG.md` keeps one section per release (D-112). A step series adds its user-visible changes to the unreleased section at the top. The release pull request renames that section to `## <version> (<date>)`; CI checks it there, and the Release workflow publishes it as the release notes (`tools/ci/release_notes.sh`).
