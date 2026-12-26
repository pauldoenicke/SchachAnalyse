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
- On phones: open PGN files from other apps, share games and links into the Android app, go back by gesture. The last game with all moves that were tried out is there again after a restart

The automatic tests run on Linux and macOS. The apps for iPhone and the browser are built, but hardly tried out yet. The Android app has only been tried out in an emulator, where Stockfish does not start.

## Installing on an iPhone or iPad

The `.ipa` is not signed and in no store. A tool signs it with your own Apple Account while installing it. The app needs iOS 18 or newer.

**With [SideStore](https://sidestore.io) already on the device,** no computer is needed:

1. Download the `.ipa` from the [releases page](https://github.com/pauldoenicke/owlmate/releases) to the Files app.
2. Share the file to SideStore, which signs and installs it.
3. Let SideStore refresh the app before 7 days are over.

**With a computer** (Linux, Windows or macOS) and a cable:

1. Install [iloader](https://github.com/nab138/iloader), only from that page. It also needs `usbmuxd` on Linux and iTunes on Windows.
2. Connect the unlocked device and confirm that it trusts the computer.
3. Sign in to iloader with an Apple Account and import the `.ipa`.
4. If iOS refuses to open the app, trust your account under Settings → General → VPN & Device Management, and turn on Settings → Privacy & Security → Developer Mode. The device restarts for that.

**Good to know**

- **Seven days:** With a free account, the app stops opening after 7 days until it is refreshed or installed again. Do not delete it before that, otherwise games and settings are gone. A device can have at most 3 such apps ([limits by Apple](https://developer.apple.com/support/compare-memberships/)).
- **Your account:** Both tools are made by others and get access to the account. A second Apple Account only for this purpose is safer.
- **Games:** Open PGN files with OwlMate from the share menu, for example in Files or Mail. Copy links from Chess.com and paste them in the app.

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
