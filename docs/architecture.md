# Architecture

SchachAnalyse is one native Qt application. All platforms share the C++ code and the QML user interface.

## Modules

| Folder | Contents |
|---|---|
| `app/` | Application: QML user interface in `qml/`, C++ in `src/` |
| `core/` | Chess logic: positions, moves, games, FEN and PGN. Plain C++ without Qt |
| `engine/` | Chess engine: interface `Engine` and one implementation per kind of platform |
| `tests/` | Tests, structured like the modules |
| `packaging/` | One folder per platform with everything that is only needed for packages |
| `cmake/` | Shared CMake modules |
| `scripts/` | Scripts for generated files |
| `assets/` | Icons, pieces, backgrounds and the example game |
| `licenses/` | License texts that are part of every package |

```mermaid
flowchart LR
  main[main.cpp] --> ui[SchachAnalyseUi]
  main --> engine[SchachAnalyseEngine]
  engineTests[tests/engine] --> engine
  engine --> qtCore[Qt Core]
  tests[tests/app] --> ui
  ui --> qt[Qt Quick, Qt Svg]
  ui --> core
  coreTests[tests/core] --> core[SchachCore]
  core --> chess[chess-library]
```

`SchachAnalyseUi` is a static library with the QML module `SchachAnalyse`. The executable only adds `main()`. Because of this, the tests load exactly the same window as the app.

### User interface

`app/src/` calculates, `app/qml/` displays. Both have one folder per topic, for example `board/`, `load/` and `settings/`. QML reaches the C++ side through singletons of the module `SchachAnalyse`:

| Singleton | Responsible for |
|---|---|
| `GameSession` | The game on the board: position, navigation, moves tried out, drawings |
| `GameLoader`, `GameSaver` | PGN and FEN from text, file and clipboard, and back |
| `Appearance`, `PieceSets`, `WindowPlacement` | Settings, stored with `QSettings` |
| `Theme` (QML) | All colors, sizes and durations. Components contain none of their own |

```mermaid
flowchart LR
  source[text, file, clipboard, other sources] --> loader[GameLoader]
  loader -- setGame --> session[GameSession]
  session --> board[BoardModel, BoardDrawing]
  session --> moves[MoveListModel]
  board --> boardQml[qml/board]
  moves --> analysisQml[qml/analysis]
```

- **Loading a game:** Everything ends in `GameSession::setGame(core::Game)`. A source that has PGN calls `GameLoader::loadText()` instead, which also handles messages and the choice between several games.
- **Unsaved moves:** `GameSession` knows whether the user tried out moves that are not saved. In that case `setGame()` keeps the new game waiting, and the window asks. `confirmReplacement()` or `cancelReplacement()` ends the wait. Closing the window asks as well.
- **Themes:** `settings/theme_catalog.cpp` is the only list of themes. An entry has the colors of board, accent and areas in light and dark, a set of pieces and a motif from `assets/backdrops/`. Weaker texts and lines are calculated from them. `Appearance` stores the theme and, separately, board, pieces and accent, which the user can change afterwards.
- **Moves on the board** go through `Game::explore()`. They never change the played moves.
- **Layout:** `Main.qml` positions three permanent parts: navigation, board and panel. Turning a phone or resizing the window therefore keeps every state. The limits are 980 and 1120 pixels, divided by the text size. A window that is wider than high and lower than 500 pixels counts as a lying phone.
- **Commands:** `menu/Commands.qml` defines every action once, with text, icon and shortcut. Menu and buttons only refer to it.
- **Texts** are German in the source code, wrapped in `qsTr()`, `tr()` or `translate()`. Names and comments from games are always shown as plain text, never as markup.
- **Pieces** are drawn by an image provider in the exact size of the screen pixels. A set consists of twelve files named `wK`, `wQ`, `wR`, `wB`, `wN`, `wP` and the same with `b`. Imported SVG files are checked first, because Qt Svg would load local files they refer to. An imported set is copied into the app data, in the browser into the settings.

| Platform | Difference in the user interface |
|---|---|
| macOS | Menu at the top of the screen |
| Android, iOS | No menu, own pieces are chosen as twelve files instead of a folder |
| iOS | No dialog for saving, the PGN can be copied. Closing the app does not ask about unsaved moves |
| Browser | Saving is a download, own pieces are chosen as twelve files. Closing the tab does not ask about unsaved moves |

### Chess logic

`SchachCore` is a static library in the namespace `core`. Code includes its headers as `core/<folder>/<file>.h`.

- **Position:** `Position` is immutable and always valid. It can only come from the starting position, from `readFen()` or from a legal move.
- **Game:** `Game` is a tree of moves. The main line holds the played moves, all other moves are analysis. `Game::isFinished()` only considers the result and the played moves.
- **Errors:** Reading functions report errors as enums, never as exceptions or texts. PGN issues also contain the game, line and column.
- **PGN from strangers:** `readPgn()` needs linear time and no recursion. It accepts at most 32 MiB and 500,000 games, moves, headers and issues combined.
- **chess-library:** Move generation comes from [chess-library](https://github.com/Disservin/chess-library). CMake downloads the header of a fixed commit and verifies its SHA-256 checksum, so the first configuration needs a network connection. Only `core/rules/position.cpp` includes it.

Limits:

- Only standard chess. Chess960 and other variants are rejected.
- PGN must be UTF-8.
- Dead positions are only detected by material, not by locked pawns.
- Positions that no move can lead to are rejected if the library could not handle them, for example a check by two knights.

### Engine

The app only knows the interface `Engine`. Positions are passed as FEN plus moves in UCI notation, so `engine/` does not depend on the chess logic. All calls return immediately, results arrive as signals.

| Folder | Platform | Stockfish runs as |
|---|---|---|
| `engine/uci/` | Linux, Windows, macOS, Android | official program in its own process, controlled through UCI |
| `engine/embedded/` | iOS, which does not allow other processes | library built from the official source code, in its own threads |
| `engine/web/` | Browser | npm package `stockfish` in a web worker, also controlled through UCI |

- **Scores** are always from White's point of view.
- **Searches** have a number. A new search replaces the running one, nothing more arrives for the old one.
- **Positions** are checked for their form before the engine gets them. Stockfish exits on an impossible position. The process then restarts, and the search fails with `InvalidPosition`.
- **Variants:** `engineVariants()` lists what the user can choose, `createEngine(id)` creates it. The browser has `lite` (default) and `full`, which is stronger and only downloaded when it is chosen. All other platforms have exactly one.

| Platform | Location of Stockfish in the package |
|---|---|
| Linux, Windows | `libexec/schachanalyse/` |
| macOS | `Contents/Resources/stockfish`, because signing it again would break the Intel half |
| Android | `lib/arm64-v8a/libstockfish.so`, extracted during installation |
| iOS | Part of the app, the network is a file in the bundle |
| Browser | `stockfish/lite/` and `stockfish/full/` |

The official Android program is aligned to 4 KB memory pages. It is not expected to start on devices with 16 KB pages.

## Rules

- Chess logic, engine, network and user interface are separate modules. Dependencies only point from `app/` to the other modules, never back.
- Chess logic knows neither the user interface nor the network.
- QML displays data and takes input. Calculations happen in C++.
- A folder is created together with the first code that needs it.

## Platforms

`app/CMakeLists.txt` determines the platform and includes `packaging/<platform>/package.cmake`. Everything specific to a package is in that file: icons, identifiers, bundled libraries and the CPack generator.

| Platform | Difference |
|---|---|
| Desktop | Resizable window, at least 480 × 640 |
| Android, iOS | The system determines the window size |
| Browser | Single-threaded Qt for WebAssembly, loaded by `packaging/web/index.html` |

The application ID is `io.github.pauldoenicke.schachanalyse` on all platforms. It must not change after the first release, because systems would treat the app as a different one.

On Android the `versionCode` is calculated from the version: major × 1,000,000 + minor × 1,000 + patch + 1.

## Third-party components

New dependencies need a license that is compatible with GPL-3.0.

| Component | License | Used on |
|---|---|---|
| Qt | LGPL-3.0, Qt for WebAssembly GPL-3.0 | all platforms |
| [chess-library](https://github.com/Disservin/chess-library) 0.9.13 | MIT | all platforms |
| Stockfish 19 with incbin | GPL-3.0-or-later, Unlicense | all platforms |
| Stockfish.js 19.0.2 | GPL-3.0 | browser |
| Android Bionic, in Stockfish | BSD and other free licenses | Android |
| androidx, Kotlin, JSpecify, Guava | Apache-2.0, Boost code in Kotlin BSL-1.0 | Android |
| LLVM runtime | Apache-2.0 with LLVM exception | Android, browser |
| Emscripten, musl | MIT/NCSA, MIT | browser |
| ICU, xcb-util, libxkbcommon-x11 | Unicode, MIT | Linux |
| AppImage runtime with squashfuse, zstd, zlib, mimalloc, musl | MIT, BSD, zlib | Linux |
| libfuse 3.15.0 (modified, in the AppImage runtime) | LGPL-2.1 | Linux |
| libgcc, libstdc++ 15.1.0, in Stockfish 15.2.0 | GPL-3.0-or-later with GCC Runtime Library Exception 3.1 | Windows, in Stockfish also Linux |
| MinGW-w64 runtime 12 with winpthreads | MIT, BSD, public domain parts | Windows |

The icons, pieces and backgrounds are original work under GPL-3.0-or-later. `licenses/third-party.txt` contains the full texts and links to source code, `licenses/third-party-android.txt` the additional ones for Android.
