# Architecture

SchachAnalyse is one native Qt application. All platforms share the C++ code and the QML user interface.

## Modules

| Folder | Contents |
|---|---|
| `app/` | Application: QML user interface in `qml/`, C++ in `src/` |
| `tests/` | Tests, structured like the modules |
| `packaging/` | One folder per platform with everything that is only needed for packages |
| `cmake/` | Shared CMake modules |
| `scripts/` | Scripts for generated files |
| `assets/` | Icons |
| `licenses/` | License texts that are part of every package |

```mermaid
flowchart LR
  main[main.cpp] --> ui[SchachAnalyseUi]
  tests[tests/app] --> ui
  ui --> qt[Qt Quick]
```

`SchachAnalyseUi` is a static library with the QML module `SchachAnalyse`. The executable only adds `main()`. Because of this, the tests load exactly the same window as the app.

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
| androidx, Kotlin, JSpecify, Guava | Apache-2.0, Boost code in Kotlin BSL-1.0 | Android |
| LLVM runtime | Apache-2.0 with LLVM exception | Android, browser |
| Emscripten, musl | MIT/NCSA, MIT | browser |
| ICU, xcb-util, libxkbcommon-x11 | Unicode, MIT | Linux |
| AppImage runtime with squashfuse, zstd, zlib, mimalloc, musl | MIT, BSD, zlib | Linux |
| libfuse 3.15.0 (modified, in the AppImage runtime) | LGPL-2.1 | Linux |
| libgcc, libstdc++ 15.1.0 | GPL-3.0-or-later with GCC Runtime Library Exception 3.1 | Windows |
| MinGW-w64 runtime 12 with winpthreads | MIT, BSD, public domain parts | Windows |

The icons are original work under GPL-3.0-or-later. `licenses/third-party.txt` contains the full texts and links to source code.
