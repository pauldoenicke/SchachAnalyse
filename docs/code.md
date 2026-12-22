# Code guide

## Application (`app/`)

| File | Purpose |
|---|---|
| `src/main.cpp` | Starts the application and exits with code 1 if the window cannot be created |
| `src/application.h`, `src/application.cpp` | `setApplicationInfo()` sets name, version and ID, `loadWindow()` loads the main window |
| `qml/Main.qml` | Main window, follows the light and dark mode of the system |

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
| `app/tst_window.cpp` | The version is correct and the window loads and renders without QML errors |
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
