# Plan

**Status:** Implementation approved on 2026-12-22. Work packages 1 to 11 and 13 are implemented, the app has its final name OwlMate. Release 0.1.0 is published. Next is work package 22. Everything else about the status is in the [handover](handover.md).

## Goal

Evaluate games in the style of the Chess.com analysis: with the newest Stockfish version, move classifications, accuracy and coach explanations. Also playing against a friend by room code with a shared analysis. Runs on macOS, Linux, Windows, Android, iPhone and in the browser, and the look can be customized.

## Decisions

| Topic | Decision |
|---|---|
| Technology | Qt 6.12.1, C++20, QML, CMake |
| Browser | Qt for WebAssembly, single-thread variant. This means no COOP/COEP headers are needed, Stockfish runs in a Web Worker of its own |
| Phone | Native apps from the same code: `.apk` for Android, `.ipa` for iPhone and iPad, see "Phone" |
| Distribution | Installable packages only through GitHub Releases, for private installation. No publication in the App Store, Play Store or other stores |
| License | GPL-3.0-or-later (`SPDX-License-Identifier: GPL-3.0-or-later` in every source file), matching Stockfish and Qt for WebAssembly |
| Chess logic | `Disservin/chess-library` (MIT), pinned to one commit |
| Signing | Desktop without certificates for now. The `.ipa` stays unsigned, it is signed at installation. Android installs only signed APKs, for which a self-generated key is technically enough. For the developer verification by Google, see "Phone" |
| Pieces | Own sets plus import of a folder with twelve SVG/PNG files. The pieces of Chess.com are protected and are not shipped |

## Licenses

The app is under GPL-3.0-or-later and can therefore become open source. Checked on 2026-12-22:

| Component | License | Consequence |
|---|---|---|
| Stockfish, `stockfish` from npm | GPL-3.0 | Link the license text and the matching source code. For iOS, also publish own changes to the source code |
| Qt for desktop, Android and iOS | LGPL-3.0, some modules GPL-3.0 | fits GPL-3.0 |
| Qt for WebAssembly | GPL-3.0 | requires a GPL-compatible app |
| `Disservin/chess-library` | MIT | include the license text |
| Puzzle database of Lichess (from work package 23) | CC0-1.0 | no conditions, name the source anyway |
| Font Figtree | OFL-1.1 | include the license text |
| `chess.js` (only in the mockup) | BSD-2-Clause | loaded from the CDN, not in the repo |
| androidx, Kotlin, JSpecify, Guava (Android) | Apache-2.0, Boost part BSL-1.0 | text is included |
| LLVM runtime (Android, browser) | Apache-2.0 with LLVM exception | text is included |
| Emscripten, musl (browser) | MIT/NCSA, MIT | text is included |
| ICU, xcb-util, libxkbcommon-x11 (Linux) | Unicode, MIT | text is included |
| AppImage runtime with squashfuse, zstd, zlib, mimalloc, musl | MIT, BSD, zlib | text is included |
| libfuse 3.15.0 in the AppImage runtime, modified | LGPL-2.1 | text and links to the source code and the change are included |
| libgcc, libstdc++ 15.1.0 (Windows) | GPL-3.0-or-later with GCC Runtime Library Exception 3.1 | text and link to the source code are included |
| MinGW-w64 runtime 12 with winpthreads (Windows) | MIT, BSD, public-domain parts | text is included |
| MSVC runtime | proprietary | do not use, Windows is built with MinGW |
| Icons and pieces | own work, GPL-3.0-or-later | – |

- Every work package that introduces a component includes its license text immediately, so Qt from work package 1 and Stockfish from work package 3. Packages can already be built after work package 1. Work package 12 shows all texts under „Über OwlMate“ (About OwlMate).
- Graphics, pieces, sounds and trademarks from Chess.com are excluded. The name Chess.com appears only descriptively, for example at the import.
- CI searches every PR including its history for credentials with gitleaks.
- Before switching to public: check the history again, turn on secret scanning and push protection in GitHub.

## Structure

| Folder | Contents |
|---|---|
| `core/` | Position, moves, PGN/FEN, evaluation, coach. Without GUI |
| `engine/` | Interface `Engine` with UCI process (desktop, Android), built-in library (iOS) and Web Worker (browser) |
| `sources/` | Interface `GameSource` with Chess.com PubAPI, links, PGN/FEN |
| `puzzles/` | Puzzles, modes and rating. Without GUI, comes with work package 23 |
| `connections/` | Ways for two apps to reach each other: WebRTC, exchange of the invitation, connection within the app |
| `room/` | Rooms, game and presentation: the host with the rules, the guest, and the replaceable connection between them |
| `app/` | QML user interface, themes, settings, platform integration (menus, files, sharing, back gesture) |
| `tests/` | Tests, structured like the modules: `tests/core/`, `tests/app/` and so on |
| `packaging/` | One folder per system with everything that is only needed for packaging |
| `cmake/`, `scripts/` | CMake modules and helper scripts |
| `assets/`, `licenses/` | Icons, pieces and sounds, license texts |

- Dependencies point in one direction only: `app/` uses `core/`, `engine/`, `sources/`, `room/` and `connections/`, `connections/` uses only the interface of `room/`, never the other way round. `core/` knows no user interface and no network.
- In `app/`, C++ lies under `src/` and QML under `qml/`, there separated by view, for example `board/`, `analysis/`, `room/`, `settings/`.
- A folder is created only with the work package that needs it.

## Desktop

The desktop app is a native Qt application of its own, not a web page in a window. The browser gets the same user interface from the same code.

- **Menu:** on macOS in the system bar, otherwise in the window. All functions can be found there with a keyboard shortcut.
- **Files:** open and save PGN and drag it into the window. PGN files can be opened with the app by double click.
- **Window:** freely scalable from 480 × 640, full screen. Size, position and last opened games are kept.
- **Performance:** Stockfish runs as a native process with several threads. Threads and memory are adjustable.
- **Offline:** analysis, coach and PGN work without internet. Only the Chess.com retrieval, rooms and updates need it.
- **Different in the browser:** files through selection and download, no double click on PGN, Stockfish is slower.

## Phone

The phone versions are the same Qt app with the same QML. The layout follows L3 in portrait and H2 in landscape, the operation follows H1 to H7 from the [UI rules](ui-rules.md).

**Android**

- **Build:** Qt 6.12.1 for `arm64_v8a`, according to Qt with NDK r30 and JDK 21. Runs from Android 10 (API 29), because the official Stockfish is built for that. The result is an APK on the GitHub release.
- **Engine:** Stockfish 19 is officially available as `stockfish-android-arm64-universal.tar.gz` (about 80 MB). Android forbids apps to start programs from their data folder. Stockfish therefore lies as `libstockfish.so` under `libs/arm64-v8a` in the APK and starts from `nativeLibraryDir`. For this, `QT_ANDROID_LEGACY_PACKAGING` must be set to `TRUE`, otherwise the file is not unpacked. `QT_ANDROID_EXTRA_LIBS` does not fit, it loads files as a library. New versions come only with an app release. Work package 3 proves the start with a release APK on a real device.
- **Open, devices with 16 KB memory pages:** The official Stockfish is aligned to 4 KB pages and presumably does not start there. A remedy would be a build of our own from the source code. Decision of the user on 2026-12-25: for now, the app only says so clearly, and everything else works. A build of our own would be a work package of its own.
- **Economical:** fewer threads and less hash than on the desktop. In the background, the analysis pauses.
- **Files:** PGN through "Open with" and "Share", links from Chess.com likewise through "Share".
- **Signing:** The key lives only in GitHub Secrets and as a backup with the user, never in the repo. All releases use the same one, otherwise updates cannot be installed. If it is missing, `release.yml` publishes the release without an APK and warns (decision of the user on 2026-12-25).
- **Developer verification:** In 2027, Google extends it worldwide to all apps on certified devices. For private use, according to Google, three ways remain without an ID check: installation by ADB, the extended installation route that has to be unlocked once, or an account with limited distribution for up to 50 devices ([overview](https://developer.android.com/developer-verification/guides)).

**iPhone and iPad**

- **Build:** Qt 6.12.1 for iOS, from iOS 18, on a macOS runner from GitHub with `xcodebuild` and `CODE_SIGNING_ALLOWED=NO`. The result is an **unsigned `.ipa`** (ZIP with `Payload/OwlMate.app`) on the GitHub release. An Apple certificate never goes into the repo or the CI.
- **Installation:** The user signs the `.ipa` at installation with their own Apple ID, with a sideload tool or Xcode. With a free Apple ID, the app expires after seven days and has to be renewed, at most three such apps are allowed per device. With a paid developer account it lasts about a year. The README describes the way with SideStore, and with iloader on a computer. Impactor is no longer maintained since 2026-12-04.
- **Engine:** iOS allows no processes of our own, `QProcess` does not exist there, and neither does an official Stockfish for iOS. Stockfish 19 is therefore built as a library into the app from the source code of `sf_19` and runs in a thread of its own. Work package 3 uses the class `Engine` from `engine.h` with its callbacks for this, not `main.cpp` or the UCI loop. FEN and options are checked beforehand and hash stays small, because on some errors Stockfish ends the whole process and with it the app. New versions come only with an app release.
- **Permissions:** only functions that a free Apple ID can sign, so no push notifications.
- **Files:** PGN through "Open with", links from Chess.com through the clipboard. An own "Share" extension is dropped for now, the import itself stays complete.
- **Fallback:** The browser version also runs in Safari.

## Import

One input field recognizes user name, game link, PGN or FEN.

- `https://api.chess.com/pub/player/{name}/games/{jahr}/{monat}` (`{jahr}` is the year, `{monat}` the month) returns PGN, times, Elo and partly the accuracy from Chess.com. CORS is open, so the retrieval also works in the browser (checked on 2026-12-22).
- The PubAPI has no retrieval by game ID (404). `https://www.chess.com/callback/live/game/{id}` returns players and date, but is not official. With it, the matching monthly archive is found.
- The callback sends no CORS header. In the browser, the app therefore asks for the user name at links, and likewise on desktop and phone if the callback fails.
- Running games from Chess.com are rejected. The callback states this in the field `isFinished`, the archives contain only finished games.
- Links to daily games are still unchecked.
- **Search by user name** (wish of the user): `https://api.chess.com/pub/player/{name}/games/archives` lists all months. The app shows the games, newest first, and loads older months later. Filters: opponent, result, color, time control, date. Search and filters lie in `sources/`, the view for them in `app/`.
- Requests one after another, with ETag cache and waiting time after 429.

## Evaluation

Stockfish value and Elo give expected points from 0 to 1. The loss per move determines the classification, with the thresholds published by Chess.com:

| Classification | Loss |
|---|---|
| Bester Zug (best move) | 0.00 |
| Exzellent (excellent) | up to 0.02 |
| Gut (good) | up to 0.05 |
| Ungenauigkeit (inaccuracy) | up to 0.10 |
| Fehler (mistake) | up to 0.20 |
| Patzer (blunder) | over 0.20 |

- **Brillant (brilliant):** good piece sacrifice, the position afterwards is not bad and was not already completely won beforehand.
- **Großartig (great):** the only good move, clear gap to the second-best variation (MultiPV 2).
- **Verpasst (missed):** The opponent makes a mistake, the chance to win stays unused.
- **Theorie (theory):** The position is in the opening list that ships with the app.
- **Accuracy:** Start with the open Lichess formula, then compare with the accuracy values of the PubAPI. The formula of Chess.com (CAPS2) is secret, exact equality cannot be reached.

The mockup marks three moves of the Opera Game as brilliant. In a position that is already clearly won (Txd7, Db8+ in German notation), the rule decides later, not the mockup.

## Highlights on the board

- **Last move:** start and target square, in the analysis in the color of the move classification, in the game yellow.
- **Selection:** selected piece, dots on possible squares, rings around capturable pieces.
- **Check:** The king in check or checkmate gets a red square.
- **Own markings:** Right click colors a square, right click and drag draws an arrow, for the knight as an angle. Shift, Alt and Ctrl choose the color, a left click deletes. With touch, a drawing mode takes over.
- **Best move:** Arrow, on by default during the analysis (wish of the user, built with the coach view in work package 7). After a move that was not the best one, it shows the better move, together with the coach text. After a best move and in own variations it shows the best continuation. A switch and the key B turn it off, the choice is kept. The arrow looks different from own arrows and has a text beside it, so that it does not depend on the color. Never while the lock is set.
- **Preview of variations** (wish of the user, work package 7): Hovering over a move in an engine line, in a variation of the move list or in a coach text shows a small board with the position after that move, with the last move highlighted, in the current theme and turned like the large board. The large board does not change. Short delay, no flicker when moving along the line, never outside the window and never over the move itself. By touch a long press shows it, sliding the finger moves on to the next moves, lifting closes it. By keyboard it follows the focus. A click still plays the variation. Moves in the preview have accessible texts.
- **Next key move** (confirmed by the user, work package 7): Button „Nächster Schlüsselzug“ beside „Besseren Zug zeigen“, menu entry and shortcut. It jumps to the next move of the classes brilliant, great, inaccuracy, mistake, missed and blunder and starts again at the beginning after the last one. A setting limits it to the own mistakes: weak moves of the side at the bottom of the board. Without any such move it is disabled and says why.
- **Premove:** only in the game, marked red.
- In presentation mode, the other person sees markings and arrows immediately.

## Coach

- Only for finished games, together with the presentation it forms the teach mode. A game counts as finished with the result 1-0, 0-1 or ½-½ or with checkmate, stalemate or a draw on the board.
- Open PGN (`*`) and FEN positions get only the engine evaluation.
- Rule-based and offline. Motifs come from the position and engine variations: hanging piece, fork, pin, mate in n, missed win, development, king safety, sacrifice.
- Every text says what the move does and, for weak moves, what was better.
- Texts lie as templates in translation files, German first, then English.

## Stockfish

- **Desktop:** The app ships Stockfish 19, checks GitHub for new releases and asks before the download. Then check SHA-256, test-start the engine, switch over. The old version stays as a fallback.
- **Android and iPhone:** shipped in the app, new versions only with an app release.
- **Browser:** `stockfish` from npm (19.0.2, GPL-3.0). New versions come with an app release.
- **Selection:** In the settings, the user chooses which Stockfish calculates. In the browser these are „klein“ (small; 1.2 MB, default) and „groß“ (large; 79 MB, stronger, loads only after the selection, the size is shown with it). On the desktop, the installed versions are added with work package 8. On Android and iPhone there is only the shipped one.
- Threads, hash and MultiPV are read out through UCI, on iOS through the class `Engine`. Analyses are stored per engine version.
- Every package includes the license text and the link to the matching Stockfish source code.

## Room, game and presentation

Decision of the user on 2026-12-24: two apps connect directly, whoever creates the room is the host. There is no server that knows the game, because the app is for private use among friends at first. This must not be built in firmly, so that it can be replaced later without touching the rest.

- **Layers:** The room knows only an interface for the connection (send and receive messages, connected, lost). The host with the rules and the clock is an object without network and user interface. Today it lives in the app of the creator, later the same object can run in a server. A direct connection is the first implementation of the interface, a server that runs the host can become a second one.
- **Invitation** (decision of the user on 2026-12-24): for now, invitation and answer are exchanged as longer texts, without a hoster and without an account. Exchanging the connection data is an interface of its own, and text is its first implementation. Short codes and where the host runs are planned together at the end, see work package 21.
- **Trust:** The host decides about moves and clock, and could cheat with a changed app. That is accepted among friends. The guest checks every move as well.
- **Room:** two seats, nickname, no account. Nothing about the room is stored permanently.
- **Game:** The host checks moves and runs the clock. Resigning, draw, rematch and reconnecting are part of it.
- **Saving** (decision of the user on 2026-12-24): Finished games against a friend can be saved automatically on the device and then appear in the list of recent games. The app asks once how the user wants it, before the first game, when a room is created or joined. A switch in the settings changes it at any time. Without automatic saving, the button after the game stays the way to keep it. Phones and browsers have only the button, because they have no list of recent games.
- **Fairness:** The analysis exists only after the end by checkmate, draw, time or resignation. Until then, the engine, evaluation bar, coach and loading other games are locked in both apps. The host reports the end, only then does the app open the analysis. A disconnection does not lift the lock. The app cannot prevent third-party programs.
- **Presentation:** only for finished games. One person leads. Position, variations, arrows and marked squares appear for the other. The control can be handed over, whoever watches can look around freely and follow again.
- **Analysis:** The leading app calculates and shares the result, so that both see the same values. If it goes to the background on the phone, the analysis pauses, and the other person sees that.
- **Connection** (decision of the user on 2026-12-24): WebRTC data channel, reliable and in order, with a public STUN server that only helps to find the way. Always encrypted, and the secret of the invitation proves that the right two are talking. Browsers can be hosts as well. In some networks no direct way exists, then the app says so. The library and everything about WebRTC stay behind the interface for the connection, so that the structure can change later.
- **Fair play checks** (wish of the user): Both apps check each other regularly during the game. The user asked for TCP between the two apps. The checks use the existing data channel instead, because it gives the same guarantees and a separate TCP connection would need an open port in the router again. They are a layer of their own above the connection and can be replaced or extended without changing the rules of the game.
  - **During the game:** same position, moves and clocks on both sides, same version of the protocol, engine and analysis locked, and how often and how long the app was not in front. A missing or wrong answer is noted, it never ends the game by itself.
  - **After the game:** both see the same short report. Hints are no proof, so the text accuses nobody.
  - **Privacy:** Nothing about other programs, windows, files or the device is read or sent. Before joining, both see what is checked. The host can switch the checks off for a room.
  - **Limit:** The source code is open and every app runs on the device of its user. A changed app can lie, and a second device is never noticed. The documentation says so.

## Work packages

One subagent and one feature branch per work package.

| No. | Work package | Needs | Check | Status |
|---|---|---|---|---|
| 1 | CMake skeleton, empty window, `APP_VERSION`, CPack, `cmake --install` for the browser, Android and iOS build in `build.yml`, signing of the release APK | – | Linux tests green in the PR. Package build on `main` green for all six targets, APK starts in the emulator, `.ipa` on the user's iPhone | implemented, package build open |
| 2 | `core/`: moves, PGN, FEN | 1 | Perft tests, real games | implemented |
| 3 | `engine/` desktop, Android, iOS and browser | 1 | Known mates, abort, crash, on iOS also memory and runtime on the device | implemented, open on devices |
| 4 | `app/`: board with highlights, move list, themes, responsive layout, touch operation | 2 | UI rules including H1 to H5, game can be clicked through | implemented, open on devices |
| 5 | `sources/`: PubAPI, links, PGN/FEN | 2 | Tests with saved responses | implemented |
| 6 | Evaluation, accuracy, graph | 2, 3, 4 | Measure the deviation from the PubAPI accuracy | implemented, open on devices |
| 7 | Coach, arrow for the best move, preview board for variations | 6 | One test position per motif | implemented, open on devices |
| 8 | Stockfish update | 3 | Wrong hash, offline, fallback | implemented, open on Windows and macOS |
| 9 | `room/`: room and game, direct connection | 2, 4 | Two instances, disconnection, invalid moves, analysis locked until the end, fair play checks | implemented, open on devices and between two networks |
| 10 | Presentation mode, also for loaded finished games | 6, 9 | Desktop, phone and browser in the same room | implemented, open on devices and between two networks |
| 11 | Desktop integration: menus, keyboard shortcuts, files, window state | 4, 5 | UI rules D1 to D5 on three systems | implemented, open on Windows and macOS |
| 12 | Packages with icons and licenses, web output | 1–11, 13 | Installation on a clean system, Android phone and iPhone, update over the previous version | open |
| 13 | Phone integration: share and open, back gesture, background, restore, instructions for installing the `.ipa` | 4, 5, 6, 9 | UI rules H1 to H7 on an Android phone and an iPhone | implemented, checked in the Android emulator, devices in work package 26 |
| 20 | Profile pictures from Chess.com beside the players | 4, 5 | With and without a picture, offline, damaged image, foreign host, private mode of the setting, all window sizes | open |
| 16 | App languages: switch between German and English in the settings, further languages by adding a translation file | 4–11, 13 | Every view in every language without cut off text, switch without restart, no missing translations | open |
| 14 | Finish the documentation: README with images, `docs/building.md`, `docs/architecture.md` and `docs/code.md` complete, all in English | 1–13 | An agent without prior knowledge sets up, builds and tests the project alone from the docs | open |
| 15 | Performance review, then improvements in agreement with the user | 1–14 | Measurements before and after, report with proposals, implementation only after OK | open |
| 17 | Code reduction: look for unnecessary code, remove it only after confirmation by the user | 1–16 | List with proposals, implementation only after OK, all tests stay green, behavior unchanged | open |
| 18 | Current design artifacts for easier changes of the user interface | 1–17 | Every view of the app is shown, comparison with screenshots of the app, a new session finds and uses them on its own | open |
| 19 | Check of the analysis against Chess.com, adjustments only after confirmation by the user | 1–18 | Accuracy on several hundred games, move classes on games that the user reviewed on Chess.com, report with deviations and proposals | open |
| 21 | Short code for rooms and place of the host: plan together with the user first, then build | 9, 10 | Decisions of the user are written down, two apps in different networks find each other by the code, wrong and expired codes, no way to the other side | open, to be planned |
| 22 | Updates of the app: look for a newer version on GitHub, download, check and install it | 8, first release | From an older to a newer version on every system, wrong checksum, abort, offline, no space, no write permission, never during a game against a friend | open |
| 23 | Puzzles with several modes: rated, against the clock, three mistakes, puzzle of the day, themes, duel against a friend | 2, 4, 7, duel also 9 | Every mode played through on desktop, phone and in the browser, rating against known values, wrong and alternative solutions, offline, damaged puzzle file, time running out | open |
| 24 | Games against the computer: opponents of several strengths and styles | 3, 4, 6, 7 | Whole games on every strength on desktop, phone and in the browser, no illegal move, measured order of the strengths, restart during a game, analysis locked until the end unless the user asks for help | open |
| 25 | Tactics trainer: teaches motifs step by step | 7, 23 | Every lesson played through on desktop, phone and in the browser, every example checked with the engine, wrong moves explained correctly, progress survives a restart | open |
| 26 | Tests by hand on real devices, always the last work package | all others | Every point of the list below is tried on the device it names, every error found is fixed and has an automatic test where possible | open |

After work package 1, work packages 2 and 3 can run in parallel, after work package 2 then 4 and 5. The order from here on (decision of the user on 2026-12-25): work package 13, then 22 as the next one, then 12, 23, 20, 16, 14, 15, 17, 18, 19, 21, and at the end 24 and 25 (added by the user on 2026-12-26). Work package 26, the tests on real devices, always stays the last one: whatever adds features comes before it (decision of the user on 2026-12-26). The puzzles come before the languages and the documentation, so that both include them. Work packages 24 and 25 come after these, so each of them brings its own translations and its part of the documentation.

**Profile pictures (work package 20)**

- **Source:** The field `avatar` of `https://api.chess.com/pub/player/{name}`. It is missing for players without a picture, then the app shows its own neutral symbol in the color of the side.
- **Where:** Player rows beside the board and the head of the game list. In the list itself only if it stays fluent and causes few requests.
- **Sparing:** Only for games from Chess.com, one request after another, never before the game itself, cache on disk with a size limit and an expiry date.
- **Safe:** Only https and only the hosts of Chess.com (`chesscomfiles.com` for images), limits for file size and dimensions, only bitmap formats. A picture that cannot be read counts as missing.
- **Setting:** Profile pictures can be switched off. Pictures are never part of the repo, of packages or of saved PGN files.
- **Check first (state 2026-12-23):** The address is in the PubAPI, but the image server `images.chesscomfiles.com` answered a plain request with 403 and a bot check. Test with the app itself on desktop, phone and in the browser. If the server refuses, the check is not bypassed (no faked browser identity): then the app shows its own symbol, and the user may choose own pictures for names.

**Updates of the app (work package 22)**

- **Source:** the releases of this repo on GitHub. Drafts and previews do not count. Only versions that are newer than the running one are offered, never older ones.
- **When:** when the user asks for it in the settings or the menu, or at most once a day if the user has agreed, with the same question and the same switch as for Stockfish. Without an answer, the app never contacts GitHub on its own.
- **Flow:** show the version, what is new and the size, ask, download with progress and a way to stop, check the SHA-256 checksum, install, restart. Nothing is installed without a click.
- **Per system:**

| System | Installing |
|---|---|
| Linux | The AppImage replaces its own file and keeps the old one until the new one has started. Without write permission or outside an AppImage: message and link |
| Windows | Starts the new installer and closes the app |
| macOS | Replaces the app from the `.dmg`. Unsigned apps may be blocked by the system, so try first what is possible, otherwise open the `.dmg` and explain the steps |
| Android | Hands the `.apk` to the installer of the system, which asks the user. Needs a permission and the same signing key as before |
| iPhone | Apps cannot update themselves there. Only a message with a link to the release |
| Browser | Nothing to install, the page is always the published version |

- **Safe:** Only https and only the hosts of GitHub, limits for size and time, no installation with a wrong or missing checksum. File and checksum both come from GitHub, so a taken over account would not be noticed. A signature with a key of our own would close that gap, see the decision below.
- **Nothing gets lost:** never during a game against a friend or a presentation, unsaved games are asked about first, settings and games stay. If the new version does not start, the old one can be used again.
- **Reuse:** list of releases, download and checksum from `engine/update/`, made general instead of copied.
- [ ] Decision of the user: sign releases with a key of our own that only the user keeps?

**Puzzles (work package 23)**

- **Source:** the puzzle database of Lichess, `lichess_db_puzzle.csv.zst` from <https://database.lichess.org/#puzzles>. License CC0, about 6.2 million puzzles with rating, themes and openings (checked on 2026-12-25). No puzzles, names, texts or graphics from Chess.com.
- **Format:** `FEN` is the position before the move of the opponent. The first move of `Moves` leads to the puzzle, the solution begins with the second one. Every move of the solution is the only good one, except that any checkmate counts for a mate in one.
- **In the app:** a selection with good ratings and many plays, spread evenly over difficulty and themes, in a compact file made by a script. It works offline and in the browser. More can be downloaded on the desktop later, with a checksum like Stockfish.
- **Modes,** with names of our own:

| Mode | What happens |
|---|---|
| Rated | Puzzles that fit the own rating, no time limit. A mistake counts as not solved. The rating follows Glicko-2 and stays on the device |
| Against the clock | As many as possible in three or five minutes, slowly getting harder, over after three mistakes |
| Three mistakes | The same without a clock |
| Puzzle of the day | The same one for everybody on a day, chosen from the shipped file by the date, with a streak |
| Themes | Practice without a rating: motif such as fork or pin, opening, difficulty, own mistakes again |
| Duel | Two friends get the same puzzles in a room and see the score of the other one. Uses the connection of the rooms |

- **Help and explanation:** a hint shows first the piece, then the move, and the puzzle then no longer counts. Afterwards the solution can be played through, with the coach, and opened in the analysis.
- **Statistics:** rating over time, best results per mode, strong and weak themes. Only on the device.
- **Fairness:** During a game against a friend, puzzles are locked like everything else. In a duel, hints, engine and analysis are locked in both apps until its end.
- **Structure:** choosing puzzles, checking solutions, rating and the rules of the modes without Qt Quick and tested on their own, the views under `app/qml/puzzles/`. New top-level folder `puzzles/`.
- **Phone:** the board as large as possible, time and mistakes above it, everything by touch.
- [ ] Decision of the user: how large may the shipped file be? Measure first, then propose.
- [ ] Decision of the user: is the duel part of the first version, or does it follow later?

**Games against the computer (work package 24)**

- **Opponents:** about eight characters with names, pictures and short texts of our own, from beginner to full strength. Nothing from Chess.com.
- **Strength:** Stockfish limits itself with `UCI_LimitStrength` and `UCI_Elo`, from 1320 to 3190 in version 19 (checked on 2026-12-26). Weaker opponents need a way of their own: choose among several good and bad moves of a short search (MultiPV), with mistakes that people of that strength make, instead of random moves.
- **Style:** small differences such as openings, attack or exchange, taken from the same list of moves. The strength must stay as announced, so measure it with games of the opponents against each other.
- **Game:** choice of color, with or without a clock, start from the current position, resign, offer a draw, rematch. The opponent thinks for a natural time and never blocks the user interface.
- **Help,** switched on or off before the game: take back moves, a hint, warnings about blunders. A game with help is marked as such.
- **Lock:** Without help, engine lines, evaluation bar and coach are hidden until the end, so that the user plays on their own. This is a separate lock from the one for games against a friend, which stays stricter and must not be weakened. During a game against a friend, games against the computer are locked.
- **Afterwards:** analysis and coach as for every finished game, and the game can be saved as PGN.
- **Restart:** a running game comes back, on phones also after the system has ended the app.
- **Structure:** choice of moves, characters and rules without Qt Quick and tested on their own, with a fixed seed so that tests are repeatable. The views under `app/qml/bots/`. New top-level folder `bots/`.
- [ ] Decision of the user: names, pictures and number of the characters, after a proposal.

**Tactics trainer (work package 25)**

- **Difference to the puzzles:** Work package 23 lets the user practice, this one teaches. Both share the puzzle file, the check of solutions and the statistics.
- **Course:** one chapter per motif, from easy to hard: hanging piece, fork, pin, skewer, discovered attack, double check, removing the defender, deflection, overloaded piece, intermediate move, back rank, mating patterns, sacrifice, trapped piece.
- **A lesson has four steps:**

| Step | What happens |
|---|---|
| Understand | A short text and an example on the board with arrows and marks, played move by move |
| Recognize | Tap the pieces or squares that matter, without solving anything yet |
| Practice together | Easy puzzles with hints in stages: motif, piece, move |
| Practice alone | Mixed puzzles without the name of the motif, because in a game nobody announces it |

- **Wrong moves are explained:** what the answer of the opponent is and why the move does not work, with the rules of the coach. It only claims what was verified on the board, otherwise it only shows the refutation.
- **Repetition:** motifs with mistakes come back after growing pauses. A daily session of about ten minutes mixes new and old ones.
- **From own games:** missed tactics in games that were analyzed become exercises, only on the device.
- **Progress:** per motif what is learned, shaky or new. No pressure by streaks or points that run out.
- **Texts and examples:** written by us, positions from the puzzle database (CC0) or historical games. Every example is checked with the engine, so that there is only one solution.
- **Fairness:** locked during a game against a friend, like puzzles.
- **Structure:** lessons as data files and not as code, so that a new one needs no change of the program. The logic beside `puzzles/`, the views under `app/qml/trainer/`.
- [ ] Decision of the user: which motifs belong to the first version, after a proposal with one finished lesson as a sample.

**Tests by hand on real devices (work package 26)**

Collects what automatic tests and the emulator cannot show. New work packages add their points here instead of asking the user in between. The user tries them, one session prepares the packages, explains every step and fixes what is found.

| Device | Points |
|---|---|
| iPhone | Swipe from the left edge closes a view and never takes a piece along. A PGN file from Files or Mail opens, and no copy stays. Tried moves, place and view are back after the app was closed. Status bar in light and dark, landscape on both sides, keyboard. Room with a friend after a real sleep of two minutes. Dragging pieces. Analysis: speed, heat, battery. Refreshing with SideStore keeps games and settings |
| Android phone | Analysis with Stockfish, which does not run in the emulator. Time until the board appears. "Open with" and "Share" from usual apps. Back gesture and three buttons. Room after a real sleep. A line of 2 pixels at the lower edge in the emulator. A device with 16 KB memory pages, if there is one |
| Two devices in different networks | Invitation, game, interruption, rematch and presentation, also phone with desktop and with the browser |
| Mac | Start of the unsigned app, also with an Apple chip. Settings after a restart and with an open file dialog. Menu, file types, update of Stockfish |
| Windows | Installer, update over the previous version, file types, drag and drop, update of Stockfish, large text |
| Browser | Safari, Firefox, Chrome and Safari on the iPhone: start, analysis, files, room |

Done: the iPhone 16 Pro Max fills its display (2026-12-26).

**App languages (work package 16)**

- Choice in the settings: like the system, German or English. It applies immediately, without a restart.
- Everything visible is translated: views, menus, messages, coach texts, piece letters in the move list (S or N for the knight), date and number formats.
- One translation file per language (Qt Linguist), so another language needs no change to the code. CI reports missing translations.
- Until then, every new text uses `qsTr()` and the layout leaves room for longer words.

**Tests**

All run in CTest, in every PR under Linux, without internet and without real waiting times. These parts must be covered:

| Area | Tested at least |
|---|---|
| Rules | Perft against known values, castling, en passant, promotion, checkmate, stalemate, draw |
| PGN and FEN | read in and write out again, variations, comments, defective inputs without a crash |
| Engine | known mates, abort, crash, no answer |
| Import | saved responses from Chess.com, errors 404 and 429, offline, running game rejected |
| Evaluation | limits of every move classification, accuracy against known games |
| Coach | one test position and one counter-check per motif |
| Room | invalid moves, clock, disconnection and return, wrong codes |
| **Fairness** | during a game the analysis cannot be reached in any way, not even after a disconnection |
| Games against the computer | only legal moves, order of the strengths, repeatable with a fixed seed, lock without help, restart |
| Tactics trainer | every lesson and example solvable, exactly one solution, repetition and progress, damaged lesson file |
| Stockfish update | wrong checksum, abort, fallback to the old version |
| User interface | every view loads without QML errors, core flows by simulated click and touch |

**Content of the documentation (work package 14)**

- **README:** what the app can do, images, download and installation per system (also `.apk` and `.ipa` without a store), quick start, license.
- **Developer docs:** structure of the repo, building and testing per system, interfaces `Engine` and `GameSource`, the connection of rooms, CI, versions and releases, contributing.

Every work package already records its part in bullet points, so that nothing is written from memory at the end. Only what the app really can do is described.

**Course of the performance review (work package 15)**

1. **Measure, change nothing:** start time, operation and frame rate, loading large PGN, Chess.com search with a large history, analysis next to the running user interface, memory, battery and heat on the phone, package sizes, load time in the browser, CI duration. On real devices, as far as available.
2. **Report to the user:** per finding the measured value, cause, proposal, effort and expected gain.
3. **Agreement:** The user selects what is implemented.
4. **Implement and measure again:** behavior stays the same, all tests stay green, comparison before and after.

**Course of the code reduction (work package 17)**

1. **Look, change nothing:** unused code, files, assets and dependencies, duplicates, needless abstractions and options, superfluous comments, tests that check the same thing twice, unnecessary steps in scripts and CI. An agent without prior knowledge checks every proposal.
2. **List for the user:** per finding the place, why it is unnecessary, what is removed (lines, files), risk and recommendation.
3. **Confirmation:** Only what the user confirms is removed. Without confirmation nothing changes.
4. **Remove in small steps:** behavior stays the same, all tests stay green, docs and license texts are updated. Report of the lines before and after.

**Design artifacts (work package 18)**

- **Purpose:** The user tries out changes of the user interface on a clickable page before they are built in QML.
- **Content:** Replaces the old mockup with the real state of the app: every view on desktop and phone, all themes in light and dark, states such as loading and errors, and an overview of colors, sizes, buttons, icons and pieces.
- **One source:** Colors, sizes, icons and pieces are generated from the files of the app (`Theme.qml`, `theme_catalog.cpp`, `assets/`) by a script, not copied by hand.
- **In the repo:** The files are in `.claude/design/`. The artifact on claude.ai is published from them, the same address stays.
- **Used by Claude on its own:** A project skill in `.claude/skills/` loads for changes of the user interface. It says where the files are and how a change goes: first the page, then the OK of the user, then QML, then screenshots.
- **Stays current:** `scripts/check.sh` reports when the generated files no longer match the app.

**Check of the analysis against Chess.com (work package 19)**

- **Accuracy, automatic:** The PubAPI contains the accuracy of games that were reviewed on Chess.com. Compare several hundred public games: ratings from beginner to grandmaster, all time controls, short and long games, wins, losses and draws. Few requests, one after another, nothing of it in the repo.
- **Move classes, with the help of the user:** The PubAPI does not contain them. The user opens the review of about ten to twenty own games on Chess.com and passes on the classes, for example as screenshots. No automatic reading of the website. Counts per class and single moves are compared, above all brilliant, great, missed and theory.
- **Also compared:** best move, evaluation at the critical moments, name of the opening.
- **Report to the user:** mean deviation, bias and outliers per group, a table of class against class, causes, proposals with the effect on all games.
- **Adjustments:** Only what the user confirms. Tune on one half of the games and check on the other, so that the rules do not only fit the sample. Exact equality cannot be reached, because the formula of Chess.com is secret.
- **Known candidate:** Lasker–Bauer 1889, 15. Bxh7+, see the handover.

**Short code and place of the host (work package 21)**

To be planned with the user before anything is built. Until then, rooms use the longer texts.

Todo, decisions of the user:

- [ ] May the app use a public service of somebody else to find the other app over the internet? Wish so far: a short code, no hoster and no account of our own.
- [ ] Does the host stay in the app of the creator, or does it move into a server later?
- [ ] How long is a code valid, and does it also bring the players together again after an interruption?

Options for a short code. It cannot contain the connection data of WebRTC, so over the internet both apps need a place to find each other:

| Option | Short code over the internet | Needs | Drawback |
|---|---|---|---|
| Only in the same network | no, texts stay | nothing | helps only at home |
| Public relays of the Nostr network, several at the same time (proposal) | yes | nothing, the library Trystero does the same | strangers run them and see the internet addresses, but never the game |
| Small mediator of our own | yes | account at a hoster | the user does not want a hoster at the moment |
| Server that also runs the host | yes | server | costs and care, but both players trust the same neutral clock |

Todo, implementation after the decisions:

- [ ] A second implementation of the exchange of connection data. The room, its rules and the connection stay as they are.
- [ ] A code is valid once and only for a short time, attempts are limited. Short codes can be guessed, so a method such as a PAKE keeps others from reading or exchanging the connection data.
- [ ] The texts stay as a fallback.

## Open

- **Android developer verification:** Before the first Android release, the user chooses one of the three ways under "Phone".
- **Location of the browser version:** GitHub Pages needs a public repo with GitHub Free. Until then, it lies as a ZIP on the release.

## CI and release

- `ci.yml` has only one job, because GitHub rounds every job up to full minutes. It compiles and tests every PR under Linux, without a package, with `scripts/check.sh`. The same script runs locally beforehand. Errors that affect only other systems show up only at the package build on `main`.
- `build.yml` ("Build packages") starts only by hand and only from `main`, each system selectable separately, and builds packages for testing. `release.yml` builds all systems, determines the next version and creates the tag, release and checksums.
- For the packages, according to the image lists, NSIS (Windows, Inno Setup is present) and `appimagetool` (Linux) are missing on the GitHub machines. Work package 1 fixes the tool and installs it in `build.yml`.
- Work package 1 adds a job for Android in `build.yml`. For the release, the APK is signed with the user's key, otherwise only with a debug signature. `release.yml` must pass the secrets on to `build.yml` explicitly. On the runners, NDK 27 and JDK 17 are preset, so choose r30 and 21 deliberately.
- Work package 1 also adds a job for iOS on `macos-26-intel`, which builds an unsigned `.ipa`. `install-qt-action@v4` cannot yet load Qt 6.12 for iOS, because the archives have been split anew. Until aqtinstall has a new release, choose `arch: ios_device` and pin `aqtsource` to the commit `8e4ea78` of `miurahr/aqtinstall`.
- **Costs** (as of 2026-12-25): In a public repo, the standard runners are free, macOS included, larger runners are not. With a private repo, macOS costs $0.062 per minute and GitHub Free includes $12 a month, about 190 macOS minutes. Artifact storage is limited to 500 MB on GitHub Free, and the documentation names no exception for public repos, so `release.yml` deletes the artifacts of its run after publishing and test packages expire after three days. Package builds still start only by hand.
- App identifier: `io.github.pauldoenicke.owlmate`, on macOS `io.github.pauldoenicke.OwlMate`, because Qt stores the settings there under this name. Do not change it after the first release.
- With the app packages, `build.yml` expects: test cases in CTest, `CPACK_GENERATOR` for DMG, AppImage and EXE, and an install rule for the browser.
