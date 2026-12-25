# Handover

For a new session that does not know the previous chat. Rules are in [CLAUDE.md](CLAUDE.md), architecture and work packages in the [plan](plan.md), the checklist in the [UI rules](ui-rules.md). This file holds what does not belong there. Status: end of 2026-12-24.

## Where we stand

- Planning and mockup are done. The user approved the implementation on 2026-12-22. **Work packages 1 to 9 and 11 are implemented.** Work package 7 brought the coach, the arrow for the better move, preview boards and the button for the next key move. Work package 8 lets the desktop app download, check and choose Stockfish versions. Work package 9 brought games against a friend: `room/` (rules, clock, fair play checks), `connections/` (WebRTC, invitation and answer as texts) and the views with the lock of the analysis. The app of the creator is the host, without a hoster or an account of our own. Short codes and the place of the host are work package 21, to be planned with the user at the end. Next: work package 10.
- The repo was created anew with a clean history on 2026-12-22. The references (#1) to (#3) in the first commits mean pull requests of the predecessor, new numbers start at 1 again.
- **Going public** (order of the user on 2026-12-25): The history of `main` and of all pull request refs was scanned on 2026-12-25: only noreply addresses, no credentials, no local paths of the user, no real player names or game links. The logs of the CI runs and the texts of the pull requests were searched as well. Visible after the switch: the description of the libdatachannel gap (see "Rooms" below), the folder `.claude/`, and the real name of the user as author name in two commits. The user knows this. The branch `chore/prepare-public` prepares the switch: `SECURITY.md`, a release without an APK while the Android key is missing, and cleaning up artifacts after a release. The switch itself and the repo settings need an explicit yes of the user.
- "Keep my email addresses private" is on, according to the user. The check at every merge is in CLAUDE.md.

## Open topics, in this order

1. **Set up (per clone):** `git config core.hooksPath .githooks` and set the noreply address as `git config user.email`.
2. **App:** work packages from the plan, the next one is 10 (presentation mode), one agent per work package to implement and a second one without prior knowledge to review. Ask the user before every merge.
3. **Package build:** starts only on the user's order and only from `main`.
4. **When switching to public** (ordered by the user on 2026-12-25, still needs the final yes): merge `chore/prepare-public`, change the visibility, turn on secret scanning, push protection and private vulnerability reporting, import `.github/rulesets/main.json`. Before the switch, GitHub refuses the ruleset with 403 without Pro.
5. **First release** (ordered by the user on 2026-12-25): once the repo is public, so that the runners are free. Without the Android key, the release has no APK.

Done: CI for pull requests, repo settings (squash merge only, commit text from the PR title, delete branches after the merge).

## What the user wants

- Answers to the user in the chat are always in German. Commits, PR titles and comments in the code are in English, as are names, README, `docs/` and `.claude/`. Visible texts of the app are in German. README and `docs/` contain only build, architecture and code, nothing personal and nothing about Claude. That belongs in `.claude/`.
- Structure and operation follow common chess portals, above all Chess.com. Pieces, icons and name are own work, plus the import of own piece folders.
- Everything customizable: board, pieces, colors, light and dark.
- Native desktop app for macOS, Linux and Windows, plus the same user interface in the browser. Responsive.
- Also optimized for the phone, with a phone build of its own (wish of 2026-12-22). The user wants both: an `.apk` for Android and an `.ipa` for the iPhone. Details in the plan under "Phone".
- At the end a complete documentation: README and guides on how the repo works and how to use it (work package 14).
- The packages lie only on GitHub and are installed privately. No App Store, no Play Store.
- Coach explanations, highlights like on Chess.com, clean and centered icons with spacing between doubled characters.
- Playing by room code, then shared analysis in presentation mode.
- Analysis in games against friends only after the end. "Teach mode" means, by our interpretation, coach and presentation and applies only to finished games.
- Certificates for signing do not matter for now.
- The repo is to become open source later.
- The main session leads as orchestrator, subagents implement.

## Mockup

There is exactly one artifact, and its complete source is `.claude/design/index.html`. Both are identical, so the file is enough to continue working.

- **Artifact:** <https://claude.ai/artifact/1jDFqjEvUx3qacof11qV3p>, title „SchachAnalyse Entwurf“ (SchachAnalyse mockup). It is private and can be opened only with the user's Claude account.
- **Changing:** first the file in the repo, then update the same artifact from that file, do not create a second one. If that does not work with the account there, create a new artifact from the file and replace the link here.

Open `.claude/design/index.html` in the browser, no build is needed. `chess.js` and the font come from the CDN.

- **Real:** move rules, loading PGN and FEN, classifications and accuracy of the sample game, highlights, themes, menu, keyboard shortcuts, lock during the game.
- **Simulated:** room and friend "Alex" (random moves), clocks. The presentation always shows the sample game.
- **Missing:** engine, retrieval from Chess.com, network. Own games therefore have no evaluation.
- The sample is Morphy's Opera Game of 1858. The values in `EV` and `BEST` come from `https://lichess.org/api/cloud-eval`, White's point of view, per position before the move.
- „Brillant“ (brilliant), „Großartig“ (great) and „Theorie“ (theory) are set by hand there (`SPECIAL`), the other classifications are calculated from the values.
- The accuracy uses the Lichess formula: win chance `50 + 50 * (2 / (1 + exp(-0.00368208 * cp)) - 1)`, per move `103.1668 * exp(-0.04354 * Verlust) - 3.1669` (`Verlust` is the loss). The average is simple, Lichess additionally weights. The constants come from memory and must be compared with the Lichess source code before work package 6.
- The icons in the mockup and in `assets/icons` have the same paths. Always make changes in both places.

## Verified facts

| Topic | Result on 2026-12-22 |
|---|---|
| Stockfish | 19, tag `sf_19` of 2026-09-05. The GitHub API returns `digest` with SHA-256 per file |
| Stockfish files | `stockfish-macos-universal.tar.gz`, `stockfish-linux-x86-64-universal.tar.gz`, `stockfish-linux-arm64-universal.tar.gz`, `stockfish-windows-x86-64-universal.zip`, `stockfish-windows-arm64-universal.zip`, each about 80 MB |
| Stockfish for phones | Android: `stockfish-android-arm64-universal.tar.gz` and `stockfish-android-armv7-neon.tar.gz`. For iOS there is no file |
| Qt for phones | 6.12.1 is available in the Qt archive for Android (`arm64_v8a`, `armv7`, `x86`, `x86_64`) and iOS (device and simulator). iOS needs Xcode 16 and iOS 18 or newer |
| PubAPI archive | Fields per game: `url`, `uuid`, `pgn`, `time_control`, `rated`, `time_class`, `rules`, `accuracies` (not always), `white` and `black` with `rating`, `result`, `username`. Response with ETag |
| Finding a game | `url` ends in the numeric ID, whereas the `Link` field in the PGN contains the `uuid`. Compare both when searching |
| Callback | `game.id`, `game.uuid`, `game.isFinished`, `game.pgnHeaders` (with `Date`, `White`, `Black`) |
| Qt | 6.12.1 is available with `wasm_singlethread` and `qtwebsockets`, the matching Emscripten is 5.0.5 |
| Move classifications | Thresholds from help article 8572705 of Chess.com |

## Tested and not tested

- **Tested:** `next-version.sh` with ten cases (docs only, first `feat`, `fix`, pre-releases, incompatible change before and after 1.0.0 and more), the push hook with eight cases, the mockup in Chromium at 1360, 900 and 375 px width.
- **First package build on 2026-12-22:** Windows (including installation and start), Android and browser build, only the upload failed because the account's artifact storage was full. Linux builds, the check of the AppImage has been corrected since, but has not run again. macOS and iPhone were never started, GitHub had no Mac machine free.
- **Next package build only when the app exists** (wish of the user, free quota). Errors of the systems are then fixed together.
- **Not checked:** mockup in Safari and Firefox, 200 % font size, screen reader.

- **Known limit of the move classes:** A sacrifice whose material comes back within nine half-moves counts as a sham sacrifice. Lasker–Bauer 1889, 15. Bxh7+ is therefore only "best move". Tune the rules with more games later.

- **Stable results:** Positions of a game are searched with a fixed number of nodes, one thread and an empty hash, several engines side by side. The same game gets the same classes with the same Stockfish network. The variant "lite" in the browser has another network and can differ. Even two searches with 20 million nodes agree on only 78 % of the classes, so "Normal" with 73 % is close to what is possible.
- **Coach texts:** An independent reading of 120 sentences found 84 % correct. The coach only claims what `core/coach` has verified on the board, so prefer silence to a doubtful sentence. A check by a script of the same author is not enough, it had claimed 89 % when 64 % were correct.
- **Stockfish updates:** Tested against the real GitHub on Linux. Open on Windows and macOS: Gatekeeper, virus scanners, renaming while the program runs. File and checksum both come from GitHub, so a compromised account of the Stockfish project would not be noticed. Child processes of a trial run are not ended.
- **Desktop:** Every file opens in a window of its own on Linux and Windows, macOS passes it to the running app. Open on Windows and macOS: file types, installer, menu of the program, drag and drop with the list of file types that Qt brings along. The AppImage may show dialogs of Qt instead of the system under KDE, check that at the package build.
- **Saving:** "Speichern" only overwrites a file if `core::keepsEverything()` proves that nothing gets lost. Keep that rule for every new way to save.
- **Fonts:** The GitHub machine has other fonts than the computer of the user. Run the tests of `app` with Liberation Sans, DejaVu Sans and a font with high lines such as Adwaita Sans before a push, each alone in its own `FONTCONFIG_FILE`. On the computer of the user, the three files are `~/.cache/schachanalyse-build/fonts/{dejavu,adwaita,liberation}.conf`.
- **Slow machine:** GitHub is much slower than the computer of the user. Before a push, also run all tests once on two cores: `taskset -c 0,1 ctest --test-dir <build> --parallel 4`. Wait for the state that a test needs, never for a rounded text or a fixed time.
- **Rooms:** libdatachannel with Mbed TLS lets a guest in without a certificate, also in its newest version. `isRightPeer()` refuses that, and `tst_missing_certificate` proves it. The user does not want a report to its developers. Keep both when updating the library.
- **Games against a friend:** Tested on one computer, between two windows and over real WebRTC on 127.0.0.1. Open: two computers in different networks, phones, browser, Windows and macOS.
- **The lock** held in an independent review, also with several windows, crashes and restarts. Known limit: whoever deletes the file with the stored seat by hand after a crash gets rid of the lock.
- **Way into a room:** `RoomWay` brings its own steps, texts and settings, so another connection needs no change of the views. A server as host needs more: `FriendGame::resume()` and some texts still assume that the room ends with the app of its creator. `tests/app/friend/memory_rooms.h` proves it with a short code and no answer.
- **Never end processes by name** (`pkill stockfish`), the user runs the app at the same time.

## Working routine

- **Updates:** The user wants short interim updates in German during longer work. No scheduled continuation and no autostart without being asked.
- **Sessions** (decision of the user on 2026-12-25): The work stays in Claude Code on the computer of the user, and this repo is the only maintained source. Every larger work package starts in a new session in the main folder of the repo, with the prompt at the end of this file. So everything that the next session needs has to be in here before a package counts as done.
- **Work package:** one worktree and branch per package, one subagent implements, the main session reads the diff and runs the tests, a second subagent reviews, then one push and one pull request.
- **Limits for every subagent:** at most 5 or 6 parallel compiler jobs, because 74 at once once filled 16 GB of memory. Build folders on the disk, own XDG folders, never the real settings of the user, no processes ended by name.
- **Before a push:** `scripts/check.sh`, all tests on two cores, tests of `app` with three fonts, view the images, search the diff for private addresses and paths.
- **Merge, only after the OK of the user:** `gh pr merge <no.> --squash --match-head-commit <sha> --author-email <noreply address> --subject "<title> (#<no.>)" --body ""`, then check the addresses as CLAUDE.md says and remove the worktree. Move a branch that builds on it with `git rebase --onto origin/main <old base>`, a merge would give false conflicts.
- **CI:** look at the result when it is there, do not poll, no auto-merge. The first run of a new branch compiles nearly everything, because it only sees its own cache and that of `main`. That takes about 25 minutes, later runs much less.
- **What an agent claims about quality** needs an independent check, see the coach texts above.

## Decisions by the user

**Made on 2026-12-22**

- License GPL-3.0-or-later, app identifier `io.github.pauldoenicke.schachanalyse`
- Pull requests only with the cheap Linux test, packages only on order and from `main`
- Single positions (FEN) may be evaluated even if their origin cannot be recognized. Running Chess.com games are rejected by link and search
- App themes change background, accent, board and pieces together. „Klassisch“ (classic) is the default
- The app asks before own moves get lost. Closing a browser tab, quitting on the iPhone and swiping away on Android are accepted exceptions
- The user chooses which Stockfish calculates, in the browser "lite" is the default
- For testing there is an iPhone, but no Android device. The `.apk` is checked in the emulator

**Made on 2026-12-22 and 2026-12-23, later on those days**

- Games are also found by the Chess.com username, with history and filters. The filter stays when the player changes
- The old German commits on `main` stay as they are
- Mate in one counts as the best move, not more. Variations get no classes
- Arrow for the best move is on by default, a preview board shows variations on hover. The button "Nächster Schlüsselzug" (next key move) was approved after its explanation
- Performance review, code reduction and changes after the check against Chess.com: first a report, changes only after confirmation

**Made on 2026-12-24**

- **Rooms:** two apps connect directly, the creator is the host. No hoster and no account of our own. The structure stays replaceable. Fair play checks run over the same data channel. Long texts for now, the short code is work package 21
- **Saving games against a friend:** a question before the first room and a switch in the settings
- **No report** to the developers of libdatachannel about the missing check of the certificate
- **Going public:** ordered on 2026-12-25 after the history scan. Never change the visibility without an explicit yes in the chat.

**Made on 2026-12-25**

- **Presentation also for loaded games:** finished games from a PGN file, pasted PGN or Chess.com can be presented, not only right after a game in a room. Part of work package 10
- **Release without Android key:** the release is published without an APK instead of aborting

**Open**

- Screenshots of about ten to twenty own games reviewed on Chess.com, from the user, for work package 19
- Way for the Android developer verification and signing key (before the first Android release)
- Location of the browser version, postponed to later

## Review of the branches

An independent agent without prior knowledge reviewed both branches on 2026-12-22. `chore/ci-release` had no blockers, `docs/plan-entwurf` had four.

**Fixed and retested**

- Mockup: new game playable after a presentation, presentation ends for open games, names and tooltips for icon buttons, keyboard focus on the board, result at the end of a PGN, decimal comma, color choice, PGN with own start position, no move from an old game, graph only for the sample game, SRI hash for `chess.js`
- Release: errors in the version script abort the run, pre-releases do not count, incompatible changes only through `!`
- Workflows: version through an environment variable, `shellcheck` also checks the hook
- Plan: license texts are included from the work package that introduces the component

**Left as it is on purpose**

- Board coordinates do not reach the contrast from B1 and board squares on the phone do not reach the 44 px from B3. Both are listed as an exception in the UI rules, the user can change that.
- In the mockup, pieces are moved only by click. Dragging with the mouse (B5) comes in work package 4.
- The tools for packaging are fixed by work package 1, see the plan.

## Starting prompt for a new session

```text
You are taking over SchachAnalyse. First read .claude/CLAUDE.md, .claude/handover.md, .claude/plan.md and .claude/ui-rules.md.

Work through the list "Open topics" in .claude/handover.md in order. First check which of them are already done. Keep going on your own until you need something from me.

Ask me explicitly before you merge anything to main, import the ruleset, or change repo settings. For the app you are the orchestrator: one subagent per work package implements it, you review the diff and the tests.

Answer in German and begin with a short overview: what is done, what comes next and what you need from me.
```
