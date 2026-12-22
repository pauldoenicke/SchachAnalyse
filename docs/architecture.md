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
| `assets/` | Icons |
| `licenses/` | License texts that are part of every package |

```mermaid
flowchart LR
  main[main.cpp] --> ui[SchachAnalyseUi]
  main --> engine[SchachAnalyseEngine]
  engineTests[tests/engine] --> engine
  engine --> qtCore[Qt Core]
  tests[tests/app] --> ui
  ui --> qt[Qt Quick]
  coreTests[tests/core] --> core[SchachCore]
  core --> chess[chess-library]
```

`SchachAnalyseUi` is a static library with the QML module `SchachAnalyse`. The executable only adds `main()`. Because of this, the tests load exactly the same window as the app.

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

The icons are original work under GPL-3.0-or-later. `licenses/third-party.txt` contains the full texts and links to source code, `licenses/third-party-android.txt` the additional ones for Android.
