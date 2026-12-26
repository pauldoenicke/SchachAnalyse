# Handover

For a new session that does not know the previous chat. Personal notes are in `handover.local.md`, which exists only on the computer of the maintainer and is ignored by git. Rules are in [CLAUDE.md](CLAUDE.md), architecture and work packages in the [plan](plan.md), the checklist in the [UI rules](ui-rules.md). This file holds what does not belong there. Status: 2026-12-26.

## Where we stand

- Planning and mockup are done. The user approved the implementation on 2026-12-22. **Work packages 1 to 11 and 13 are implemented.** Work package 7 brought the coach, the arrow for the better move, preview boards and the button for the next key move. Work package 8 lets the desktop app download, check and choose Stockfish versions. Work package 9 brought games against a friend: `room/` (rules, clock, fair play checks), `connections/` (WebRTC, invitation and answer as texts) and the views with the lock of the analysis. The app of the creator is the host, without a hoster or an account of our own. Short codes and the place of the host are work package 21, to be planned with the user at the end. Work package 10 brought the presentation: `room/presentation/` and `app/src/presentation/`. The app has its final name OwlMate, before it was called SchachAnalyse. The repo was renamed as well. Work package 13 brought the integration into phones: `packaging/android/`, `packaging/ios/`, `app/src/load/incoming_games.*`, `app/src/game/session_*` and `app/src/navigation/`. Next: work package 22.
- The repo was created anew with a clean history on 2026-12-22. The references (#1) to (#3) in the first commits mean pull requests of the predecessor, new numbers start at 1 again.
- The history of `main` and of all pull request refs was searched for credentials and personal data on 2026-12-25, together with the logs of CI and the texts of the pull requests. No credentials and no private addresses were found.

## Open topics, in this order

1. **Set up (per clone):** `git config core.hooksPath .githooks` and set the noreply address as `git config user.email`.
2. **Try work package 13 on an iPhone:** after a package build from `main`. See "Phones" below for what only a device can show.
3. **App:** the next work package is 22 (updates of the app), see the order in the plan, one agent per work package to implement and a second one without prior knowledge to review. Ask the user before every merge.
4. **Windows:** Release 0.1.0 has no installer, because 8 tests failed. In the run 51925657127, 90 of 91 passed on real Windows. The last one, `secondFingerEndsTheChoice` in `app.coach.coach_view`, relied on the order of two timers and is corrected since. Confirm that with "Build packages" for Windows, then release without `skip_windows`. The log now shows the output of QtTest. `docs/building.md` describes the tests with Wine.
5. **Small follow-up, wanted by the user:** an entry in "Partie laden" for games that were put aside, see "Stored session on phones" below. In the same pull request: with the metrics of Segoe UI at 200 % text size, the notice on `PlayPage.qml` reaches beyond the page (offer of a draw, friend away, interrupted). `app.friend_view` shows it on Linux with the font Selawik.
6. **Devices:** try the packages for Mac with an Apple chip and browser. On the Mac, check that settings survive a restart and an open file dialog.
7. **Layout loop:** going from 200 % text size to 100 % makes Qt report "recursive rearrange" for `CoachButtons` in `AnalysisPage.qml`. Find out whether users see it, then fix it. Since `tst_themes` starts with clean settings, no test shows it.

Done: CI for pull requests, public repo with secret scanning, push protection, private reporting and the ruleset for `main`, repo settings (squash merge only, commit text from the PR title, delete branches after the merge).

## Mockup

The complete source is `.claude/design/index.html`.

- **Changing:** first the file in the repo, then the published copy from that file.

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
- **Next package build only when the app exists**. Errors of the systems are then fixed together.
- **Not checked:** mockup in Safari and Firefox, 200 % font size, screen reader.

- **Known limit of the move classes:** A sacrifice whose material comes back within nine half-moves counts as a sham sacrifice. Lasker–Bauer 1889, 15. Bxh7+ is therefore only "best move". Tune the rules with more games later.

- **Stable results:** Positions of a game are searched with a fixed number of nodes, one thread and an empty hash, several engines side by side. The same game gets the same classes with the same Stockfish network. The variant "lite" in the browser has another network and can differ. Even two searches with 20 million nodes agree on only 78 % of the classes, so "Normal" with 73 % is close to what is possible.
- **Coach texts:** An independent reading of 120 sentences found 84 % correct. The coach only claims what `core/coach` has verified on the board, so prefer silence to a doubtful sentence. A check by a script of the same author is not enough, it had claimed 89 % when 64 % were correct.
- **Stockfish updates:** Tested against the real GitHub on Linux. Open on Windows and macOS: Gatekeeper, virus scanners, renaming while the program runs. File and checksum both come from GitHub, so a compromised account of the Stockfish project would not be noticed. Child processes of a trial run are not ended.
- **Desktop:** Every file opens in a window of its own on Linux and Windows, macOS passes it to the running app. Open on Windows and macOS: file types, installer, menu of the program, drag and drop with the list of file types that Qt brings along. The AppImage may show dialogs of Qt instead of the system under KDE, check that at the package build.
- **Saving:** "Speichern" only overwrites a file if `core::keepsEverything()` proves that nothing gets lost. Keep that rule for every new way to save.
- **Fonts:** The GitHub machine has other fonts than a usual desktop. Run the tests of `app` with Liberation Sans, DejaVu Sans and a font with high lines such as Adwaita Sans before a push, each alone in its own `FONTCONFIG_FILE`.
- **Slow machine:** GitHub is much slower than a usual desktop. Before a push, also run all tests once on two cores: `taskset -c 0,1 ctest --test-dir <build> --parallel 4`. Wait for the state that a test needs, never for a rounded text or a fixed time.
- **Rooms:** libdatachannel with Mbed TLS lets a guest in without a certificate, also in its newest version. `isRightPeer()` refuses that, and `tst_missing_certificate` proves it. Keep both when updating the library.
- **Games against a friend:** Tested on one computer, between two windows and over real WebRTC on 127.0.0.1. Open: two computers in different networks, phones, browser, Windows and macOS.
- **The lock** held in an independent review, also with several windows, crashes and restarts. Known limit: whoever deletes the file with the stored seat by hand after a crash gets rid of the lock.
- **Presentation:** The host of the room decides who leads, every request carries the epoch that the sender knows. The app that began is the source of the analysis of the game, the leader of that of the board. Moves that the leader tries out stay in the game of the follower, because `core::Game` cannot remove any, at most 4500. Two independent reviews: the lock held, and no way around it was found. Open: phones, browser, two real networks.
- **Order of signals:** `GameSession` puts the game on the board first and announces the change afterwards. Keep that, others read the session from these signals.
- **Way into a room:** `RoomWay` brings its own steps, texts and settings, so another connection needs no change of the views. A server as host needs more: `FriendGame::resume()` and some texts still assume that the room ends with the app of its creator. `tests/app/friend/memory_rooms.h` proves it with a short code and no answer.
- **Phones:** Tested on Linux and in the emulator with Android 17: open and share, back, process death, rotation, edges of the display, and a room with a Linux app after two minutes in the background. **Open on an iPhone:** margins at the Dynamic Island and home indicator, status bar, swipe from the left edge, "Open with" and the deletion of the copy, room after a real sleep. **Open on an Android phone:** analysis with Stockfish, which crashes in the translation of the emulator, 16 KB memory pages, and a line of 2 pixels at the lower edge that probably comes from the software renderer there.
- **SideStore:** The `.ipa` of 0.1.0 was signed with the signing code of SideStore and a throwaway certificate, all hashes and the signature are right. SideStore appends the team identifier to the bundle identifier, so never compare with the compiled-in one on iOS.
- **Stored session on phones:** `last-session.json` may be the only copy of unsaved moves. What cannot be restored is put aside as `last-session.aside-<n>.json`, never overwritten. After the message about it is closed, no way in the app leads there. The user wants an entry in the view for loading, as a small change of its own.
- **Former name:** `OldNameTakeover` copies settings and data of SchachAnalyse once, see `docs/architecture.md`. Remove it after a few releases. Tested only on Linux, open on Windows (registry) and macOS (preferences).
- **Identifier on macOS:** `io.github.pauldoenicke.OwlMate`, unlike the lowercase one of all other systems, so that Qt and macOS use the same domain for the settings. Set in the top-level `CMakeLists.txt`. Check at the first Mac build that settings survive a restart and an open file dialog.
- **Never end processes by name** (`pkill stockfish`), the app may be running at the same time.

## Working routine

- **Work package:** one worktree and branch per package, one subagent implements, the main session reads the diff and runs the tests, a second subagent reviews, then one push and one pull request.
- **Limits:** at most 5 or 6 parallel compiler jobs, because many at once fill the memory. Build folders on the disk, own XDG folders, never the real settings of a user, no processes ended by name.
- **Before a push:** `scripts/check.sh`, all tests on two cores, tests of `app` with three fonts, view the images, search the diff for private addresses and paths.
- **CI:** The first run of a new branch compiles nearly everything, because it only sees its own cache and that of `main`. That takes about 25 minutes, later runs much less.

## Open decisions

- Reviewed games from Chess.com to compare with, for work package 19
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
You are taking over OwlMate. First read .claude/CLAUDE.md, .claude/handover.md, .claude/handover.local.md, .claude/plan.md and .claude/ui-rules.md.

Work through the list "Open topics" in .claude/handover.md in order. First check which of them are already done. Keep going on your own until you need something from me.

Ask me explicitly before you merge anything to main, import the ruleset, or change repo settings. For the app you are the orchestrator: one subagent per work package implements it, you review the diff and the tests.

Answer in German and begin with a short overview: what is done, what comes next and what you need from me.
```
