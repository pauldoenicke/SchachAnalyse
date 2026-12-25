# OwlMate

A native chess analysis app built with Qt 6, C++20 and QML. One code base for Linux, Windows, macOS, Android, iOS and the browser.

**Status:** in development. Packages are on the [releases page](https://github.com/pauldoenicke/owlmate/releases), they are not signed. Windows and Android will follow. The user interface is in German, more languages will follow.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/analysis-dark.png">
  <img src="docs/images/analysis-light.png" alt="Analysis on the desktop: board with the played mistake and an arrow for the better move, coach text, evaluation graph and move list with move classes">
</picture>

*The coach explains a mistake in Morphy's Opera Game of 1858 and shows the better move.*

| Coach on the phone | Games of a Chess.com player | Game against a friend |
|:---:|:---:|:---:|
| <img src="docs/images/phone-coach.png" width="250" alt="Analysis on the phone: board above, coach text and controls below"> | <img src="docs/images/phone-search.png" width="250" alt="List of games with result, rating, time control and accuracy"> | <img src="docs/images/phone-friend.png" width="250" alt="Running game with clocks, move list and buttons for draw and resignation"> |

![Four of the eight themes: ocean, wood, forest and berry](docs/images/themes.png)

*Four of the eight themes, each in light and dark. Board, pieces and colors can also be combined freely. Names and games of the search are invented.*

## Features

- Board with moves by click, drag and touch, variations, own marks and arrows
- Analysis with Stockfish 19: move classes, accuracy, evaluation graph, engine lines and names of openings. The same game gets the same result with the same Stockfish network
- Coach that explains moves in words, with an arrow for the better move, preview boards for variations and a jump to the next key move
- Search for the games of a Chess.com player, with filters, or open a game link, PGN or FEN
- Games against a friend: two apps connect directly, without a server for the game and without an account. With clocks, draws, rematch and coming back after an interruption. The analysis is locked in both apps until the game is over
- Presentation: look at a finished game together, right after playing it or by invitation. One person leads, moves, arrows and marked squares appear on the other board, and both see the same analysis
- New Stockfish versions on the desktop: search on GitHub, download after a question, check with SHA-256, choice between the installed versions
- PGN files by double click, drag and drop or from the list of recent games. Saving never overwrites anything that would get lost
- Eight themes in light and dark, custom colors and imported piece sets
- Layouts for desktop, tablet and phone

The automatic tests run on Linux and macOS. The apps for iPhone and the browser are built, but hardly tried out yet.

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

On Linux the app is then at `build/app/OwlMate`.

## Documentation

- [Building](docs/building.md): requirements, all platforms, packages, continuous integration
- [Architecture](docs/architecture.md): modules, dependencies, platform differences, third-party components
- [Code guide](docs/code.md): source files, tests, scripts and conventions

## License

[GPL-3.0-or-later](LICENSE). License texts of all bundled components are in [licenses/](licenses).

OwlMate is not affiliated with Chess.com.
