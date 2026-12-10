# Agent Instructions

## Build & Verify
- Build: `make -j$(nproc)` (or `make clean && qmake6 blacklands.pro &&
  make -j$(nproc)` before trusting a build). Expect zero NEW warnings.
- Verify logic with an isolated headless harness (see
  `docs/VERIFICATION_HARNESS.md`). Do **not** run the game or `make check` unless
  asked: `make check` runs `./blacklands --selftest`, which boots the game (it does
  not run the tests) and hangs. There is no `make test` target.
- Full workflow, conventions, gotchas: `docs/AGENTS_GUIDE.md`. Feature recipes:
  `docs/ADDING_FEATURES.md`.

## Repository Index
For module breakdown and architecture links, see `./llms.txt` and
`docs/CODE_DOCS.md`.

Guardrail: Ask before removing any features or headers.