# SchachAnalyse

A native chess analysis app built with Qt 6, C++20 and QML. One code base for Linux, Windows, macOS, Android, iOS and the browser.

**Status:** early development. The app currently opens an empty window. Chess features follow module by module.

## Quick start

Requirements: Qt 6.12, CMake 3.25 or newer, Ninja and a C++20 compiler (MinGW-w64 15.1 on Windows).

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build
```

```bash
ctest --test-dir build --output-on-failure
```

On Linux the app is then at `build/app/SchachAnalyse`.

## Documentation

- [Building](docs/building.md): requirements, all platforms, packages, continuous integration
- [Architecture](docs/architecture.md): modules, dependencies, platform differences, third-party components
- [Code guide](docs/code.md): source files, tests, scripts and conventions

## License

[GPL-3.0-or-later](LICENSE). License texts of all bundled components are in [licenses/](licenses).

SchachAnalyse is not affiliated with Chess.com.
