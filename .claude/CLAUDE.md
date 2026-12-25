# SchachAnalyse

Chess analysis with Qt 6 and C++20 for macOS, Linux, Windows, Android, iPhone and the browser. License: GPL-3.0-or-later.

- Plan, architecture and work packages: [plan.md](plan.md)
- New session? Read the handover first: [handover.md](handover.md), then `handover.local.md` in the main folder, if it exists
- UI rules that every change is checked against: [ui-rules.md](ui-rules.md)
- Clickable mockup: [design/index.html](design/index.html)

## Way of working

- **Go-ahead:** The user approved the implementation on 2026-12-22. If something about the subject matter is unclear, ask and do not continue at that point.
- **Orchestrator:** The main session plans, assigns and reviews. Subagents write the app code, one per work package from `.claude/plan.md`. The assignment names files, interfaces, limits and the check for the work package.
- Extensive reading, research and the independent review of a diff also go to subagents. They report only the result, evidence and open points, so that the main session keeps the overview. It does small changes and single commands itself.
- Whoever implemented a work package does not review it: before every PR with app code, a second subagent without prior knowledge reads the diff.
- Merges, settings, approvals and questions to the user always stay with the main session.
- Subagents run in parallel only if their work packages change no common files and do not depend on each other.
- The main session reads every diff and runs the tests itself before a work package counts as done.
- **Tests for what matters:** Every work package brings automatic tests for its core functions, including error cases. What must be tested is listed in the plan under "Tests". Every fixed bug gets a test that shows it beforehand. Tests for minor things are not needed.
- **Docs:** README and `docs/` contain only the build, the architecture and a description of the code. Planning and everything about working with Claude belong in `.claude/`. Personal matters, such as wishes, decisions and devices of the user, belong only in `.claude/handover.local.md`, which git ignores. Every work package adds its parts to `docs/architecture.md` and `docs/code.md`.
- After every work package, update the status in `.claude/plan.md` and `.claude/handover.md`, and personal decisions in `.claude/handover.local.md`, so that a new session can continue from there.

## Feature branches

- Never work or push directly on `main`. The only exception is the very first commit of the repo.
- Before every push, `.githooks/pre-push` checks sender addresses and credentials. In every new clone, first set `git config core.hooksPath .githooks`. Never bypass the check with `--no-verify`, fix the finding instead.
- One branch per work package, from the current `main`: `feature/…`, `fix/…`, `chore/…` or `docs/…`, in lowercase.
- Changes go to `main` only by pull request with squash merge, when `ci-ok` is green.
- The PR title is a Conventional Commit and determines the release: `feat:` raises minor, `fix:` and `perf:` raise patch, `!` marks an incompatible change. Other types trigger no release.
- **Commits, pull request titles and descriptions, comments, names, README, `docs/` and `.claude/` are in English.** Names include files, functions, variables, workflow steps and messages of scripts. This applies to PR titles too, because they become the commit message at the squash merge. Visible texts of the app are in German. Answers to the user in the chat are always in German.
- On feature branches of the app work packages, the main session may commit, push and create pull requests. Every merge needs an explicit OK from the user.
- **Check the sender address at every merge:** At the merge, set the noreply address: `gh pr merge <no.> --squash --author-email <noreply address>`. Right after that, run `git fetch` and `git log origin/main -1 --format='%ae %ce'`: the author must be the user's noreply address, the committer `noreply@github.com`. If any other address appears, merge nothing more and inform the user immediately.

## Open source

The repo will become public later, with its full history. Every commit is written as if it already were.

- No credentials in the repo: no passwords, tokens, API keys, certificates, private keys or `.env` files, not even in tests, examples or logs. They live in GitHub Secrets or locally outside the repo.
- Commits only with the GitHub noreply address. Before the first commit in a new clone, check `git config user.email` and set it for this repo.
- No personal data: no private addresses, local paths or names of fellow players. Test games are historical or invented.
- The app itself needs no secret keys. Everything that is inside the app counts as public, including addresses of servers.
- A key that was committed by mistake counts as known: first revoke and replace it, then remove it.
- New dependencies only with a GPL-3.0-compatible license. License and source go into the table in `docs/architecture.md`.

## Folders and files

- The folder structure is in the plan under "Structure". New top-level folders only if the plan names them.
- If a module has several topics, each gets a subfolder, for example `core/notation/` for PGN and FEN. Single files do not need a subfolder of their own.
- One task per file, named after what is in it. No catch-all files such as `utils` or `helpers`.
- Chess logic, engine, network and user interface stay separate. QML displays and takes input, the calculation is done in C++.
- If a file becomes hard to read, split it by task, not by line count.

## Product rules

- Every function works on the desktop, on the phone and in the browser. Differences lie only behind the interfaces `Engine` and `GameSource`.
- **Phone from the start:** Every user interface is also designed and checked for the phone, not adapted afterwards. The rules H1 to H7 in `.claude/ui-rules.md` apply. Everything that needs right click, hover or keyboard has an equivalent way by touch.
- **Distribution:** Installable packages exist only through GitHub Releases, for private installation. Nothing is published in an app store.
- **Save CI minutes:** Everything that can run locally runs locally. Before the push, `scripts/check.sh` must be green, then one push is made instead of many steps. The pipeline builds packages only when the app is ready. Until then, build locally what works under Linux: AppImage, Android and browser. Platform errors are collected and fixed together. Limit parallel compilers (`CMAKE_BUILD_PARALLEL_LEVEL`), several builds at once can use up all memory. Put build folders on the disk (`~/.cache/schachanalyse-build`, with `TMPDIR`), because `/tmp` can be a small RAM disk. Before a push, run the tests of the user interface also with a wide font such as DejaVu Sans, which CI uses.
- **Compiling:** In a pull request, the CI only compiles and tests under Linux, without a package. All app packages (`.exe`, `.dmg`, `.AppImage`, `.apk`, `.ipa`, browser) are built only when the user starts the workflow "Build packages" (each system selectable separately) or "Release" (publishes) or explicitly orders it, and only from `main`.
- Every UI change is checked against `.claude/ui-rules.md`. The result with screenshots goes into the PR.
- No graphics, pieces, sounds, texts or trademarks from Chess.com in the repo. Use own files or files with a GPL-compatible license, with a source reference.
- In a game against a friend, the analysis is available only after the end. Until then, the engine, evaluation bar, coach and loading other games are locked in both apps.
- The teach mode (coach and presentation) exists only for finished games. Open games and plain FEN positions get only the engine evaluation.
- Requests to Chess.com run one after another and with a cache.
