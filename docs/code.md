# Code guide

## Application (`app/`)

| File | Purpose |
|---|---|
| `src/main.cpp` | Starts the application and exits with code 1 if the window cannot be created |
| `src/application.h`, `src/application.cpp` | `setApplicationInfo()` sets name, version and ID, `loadWindow()` loads the main window |
| `src/game/game_session.*` | `GameSession`: the game on the board, navigation, moves by the user, promotion |
| `src/game/move_list_model.*` | `MoveListModel`: moves, variations, comments and result as rows |
| `src/game/move_text.*` | Moves with German piece letters, comments without embedded commands |
| `src/game/player.*` | `Player`: name, rating, clock and captured pieces at one position |
| `src/board/board_model.*` | `BoardModel`: the 64 squares with piece, highlights and name for screen readers |
| `src/board/board_drawing.*` | `BoardDrawing`: marked squares and arrows with their outline |
| `src/board/piece_name.*` | File name and full name of a piece |
| `src/load/game_loader.*` | `GameLoader`: PGN and FEN from text, file and clipboard |
| `src/load/text_encoding.*` | Reads UTF-8, UTF-16 and Windows-1252 |
| `src/load/game_choice_model.*` | `GameChoiceModel`: the games of a file with more than one |
| `src/load/problem_text.*` | Explains the errors of the chess logic in German |
| `src/load/game_saver.*` | `GameSaver`: PGN as file, download or in the clipboard |
| `src/pieces/piece_sets.*`, `src/pieces/piece_import.*` | Built-in and imported pieces, checks of the imported files |
| `src/pieces/svg_check.*`, `src/pieces/drawing_effort.*` | Reject drawings that load other files or take too long |
| `src/pieces/piece_image_provider.*` | Draws pieces for `image://pieces/<set>/<piece>` |
| `src/settings/appearance.*` | `Appearance`: theme, mode, colors, pieces, text size |
| `src/settings/theme_catalog.*` | All themes. A new theme is one more entry |
| `src/settings/app_theme.*` | `AppTheme`, `ThemeSurfaces` and the colors calculated from them |
| `src/settings/tinted_image_provider.*` | Draws icons and motifs in a color: `image://tinted/<color>/<file in assets>` |
| `src/settings/contrast.*` | Contrast according to WCAG 2, readable text colors |
| `src/settings/window_placement.*` | Size and position of the window |
| `src/menu/key_names.*` | Shortcuts as they are printed on a German keyboard |
| `qml/Main.qml` | Main window with the layout for desktop, tablet and phone |
| `qml/theme/` | `Theme.qml` with colors, sizes and durations, `Backdrop.qml` for the background |
| `qml/board/` | Board with input by mouse, touch and keyboard, pieces, arrows, promotion, rows of the players |
| `qml/analysis/` | Move list, controls and tools for drawing |
| `qml/load/` | Loading and saving, choice of a game, question about unsaved moves, file dialogs, drag and drop |
| `qml/settings/` | Page for the appearance |
| `qml/menu/`, `qml/navigation/` | Commands, menu bar, switching between the views |
| `qml/controls/` | Shared buttons, texts and pages |

Loading a game from another source:

```cpp
auto *session = engine.singletonInstance<GameSession *>("SchachAnalyse", "GameSession");
session->setGame(game); // core::Game, shows its start, asks first if unsaved moves would be lost
```

With PGN text, `GameLoader::loadText(text)` also reports problems and offers the choice between several games. The window reacts to `GameLoader::inputNeeded()` and `GameSession::gameChanged()`.

`APP_VERSION` and `APP_ID` come from the top-level `CMakeLists.txt` as compile definitions.

## Chess logic (`core/`)

| File | Purpose |
|---|---|
| `rules/position.h` | `Position`: legal moves, `after()` a move, check, end of the game on the board, `fen()` |
| `rules/move.h`, `rules/piece.h`, `rules/square.h` | Basic types. Castling is a king move of two squares |
| `rules/ending.h` | `Ending` applies automatically, `DrawClaims` only once a player claims the draw |
| `game/game.h` | `Game`: headers, result, tree of moves, comments, annotation glyphs, clock times, repetitions |
| `game/result.h` | `Result` and its text |
| `notation/fen.h` | `readFen()` with the reason for a rejection |
| `notation/uci.h`, `notation/san.h` | Read and write moves. SAN is read tolerantly, but only unambiguous legal moves are accepted |
| `notation/pgn_reader.h`, `notation/pgn_tokenizer.h` | `readPgn()` returns all readable games and a list of issues |
| `notation/pgn_writer.h` | `writePgn()` |
| `notation/clock.h` | Clock times in `[%clk]` comments |

`Game` has four functions for adding moves:

| Function | Use |
|---|---|
| `play()` | A played move. Refuses moves after the game has ended on the board |
| `record()` | A played move from a file |
| `explore()` | An analysis move, becomes the last alternative |
| `extend()` | An analysis move, becomes the continuation |

If a move in the main line cannot be read, `readPgn()` leaves out the game. In a variation it only leaves out the rest of that variation. If header and end of a game contradict each other, its result is open. If the result at the end is missing, the header applies.

`writePgn()` stores analysis after the last played move as a variation of that move: `1. e4 (1. e4 e5) *`. Without a played move it writes `(1. e4 e5) *`, which `readPgn()` understands, but other programs may not.

## Engine (`engine/`)

| File | Purpose |
|---|---|
| `engine.h`, `engine.cpp` | Interface `Engine` with state, options, limits, errors and signals. Drops reports about replaced searches |
| `analysis.h` | `Position`, `SearchLimit`, `Score`, `Variation`, `Analysis` |
| `create_engine.h` | `engineVariants()` and `createEngine()`, implemented once per platform folder |
| `engine_variant.h`, `engine_variant.cpp` | `EngineVariant` and the fallback to the default |
| `position_check.h`, `position_check.cpp` | Checks the form of FEN and moves |
| `analysis_collector.h`, `analysis_collector.cpp`, `search_line.h` | Combines the lines of a search into snapshots from White's point of view |
| `uci/uci_engine.*` | `Engine` through UCI, with time limits and restart |
| `uci/uci_channel.h` | Connection used by `UciEngine`: `uci/process_channel.*` or `web/worker_channel.*` |
| `uci/uci_parser.*`, `uci/line_splitter.*` | Read the output of the engine |
| `uci/stockfish_path.*` | Location of the bundled program |
| `embedded/embedded_engine.*`, `embedded/stockfish_runner.*` | `Engine` through the Stockfish library, the runner lives in its own thread |

Typical use:

```cpp
auto engine = createEngine();
connect(engine.get(), &Engine::updated, this, &View::showAnalysis);
engine->start();
engine->setOptions({.threads = 4, .hashMb = 256, .multiPv = 3});
engine->analyze({.fen = fen, .moves = {"e2e4"}}, {.depth = 20});
```

To switch the variant, delete the engine and create a new one.

## CMake (`cmake/`)

| File | Purpose |
|---|---|
| `Compiler.cmake` | Language standard and warnings |
| `BundleQt.cmake` | Installs the required parts of Qt next to the app |
| `Installer.cmake` | Settings shared by all CPack packages |
| `AppleBundle.cmake` | App bundle for macOS and iOS |
| `StockfishVersion.cmake` | Version and checksums of Stockfish, the only place to change them |
| `Stockfish.cmake` | Downloads and verifies Stockfish |
| `LicenseTexts.cmake` | List of the license texts for every package |

## Tests (`tests/`)

| Test | Checks |
|---|---|
| `app/tst_window.cpp` | Every view and dialog loads without QML errors, shortcuts, going back, window placement |
| `app/tst_board.cpp` | Moves by click, drag, touch and keyboard, castling, promotion, illegal moves, drawings |
| `app/tst_moves.cpp` | Move list with variations, navigation, players, clocks and captured pieces |
| `app/tst_load.cpp` | Loading and saving, damaged PGN and FEN, several games, clipboard, drag and drop |
| `app/tst_appearance.cpp` | Colors, stored settings, import of pieces |
| `app/tst_themes.cpp` | Contrast of every theme in light and dark, highlights on every board, choice and changes |
| `app/tst_unsaved.cpp` | Question about unsaved moves before a new game, loading and quitting |
| `app/tst_layout.cpp` | Arrangement in all important window sizes, large text, rotation, safe areas |
| `app/screenshots.cpp` | Not a test: pictures for people, see [Building](building.md#desktop) |
| `core/rules/` | Move generation against published perft results, special moves, ends of the game |
| `core/game/` | Tree of moves, repetitions, draw claims and when a game is finished |
| `core/notation/` | FEN, UCI, SAN and PGN, damaged and huge input, random changes with a fixed seed |
| `scripts/next-version-test.sh` | Calculation of the next version in temporary Git repositories |

C++ tests use Qt Test and run through CTest. The window test needs no screen, because it uses the `offscreen` platform and the software renderer. The script test runs separately:
| `engine/tst_position_check.cpp`, `engine/tst_uci_parser.cpp` | Form of positions, parsing of single lines |
| `engine/tst_uci_engine.cpp` | Protocol and failures against `engine/test_engine.cpp`, a small engine that can crash, hang or send rubbish |
| `engine/tst_stockfish.cpp` | Real Stockfish: mates, scores, variations, stopping. Runs as process, embedded library and browser variant with Node.js |
| `engine/tst_embedded_engine.cpp` | Damaged network, limits and destruction during a search |
| `engine/tst_create_engine.cpp` | Choice of the variant, location of the bundled program |
| `scripts/next-version-test.sh` | Calculation of the next version in temporary Git repositories |

The tests of the user interface use `app/app_window.h`. It loads the real window, but keeps settings, windows and dialogs away from the desktop of the person who runs them.

The tests with the real Stockfish are reported as skipped if the build does not include it.

C++ tests use Qt Test and run through CTest. They need no screen, because they use the `offscreen` platform and the software renderer. The script test runs separately:

```bash
tests/scripts/next-version-test.sh
```

## Scripts

| Script | Purpose | Run again |
|---|---|---|
| `scripts/check.sh` | Checks the scripts, builds the app and runs all tests | before every push |
| `scripts/third_party_licenses.py <Qt version>` | Collects third-party license texts into `licenses/third-party.txt` and `licenses/third-party-android.txt` | after changing the version of Qt or Stockfish or the modules in use |
| `scripts/raster_icons.py` | Generates the platform icons in `packaging/` from `assets/icons/app.svg`, needs `rsvg-convert` and `magick` | after changing the icon |
| `.github/scripts/next-version.sh` | Prints the next version, empty if there is nothing to release | – |

## Conventions

- Every source file starts with `SPDX-License-Identifier: GPL-3.0-or-later`.
- Comments and commit messages are in English. Comments explain why, not what.
- One responsibility per file, named after its contents. No collective files such as `utils`.
- CMake lists source files explicitly.
- Core functions and fixed bugs have a test.
