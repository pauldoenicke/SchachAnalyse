# Building

## Requirements

| Tool | Version | Notes |
|---|---|---|
| Qt | 6.12 or newer | Qt Quick with Controls, Dialogs and Shapes, Qt Svg and Qt Network, plus Qt Test for the tests. All of them are part of the basic installation. The packages use 6.12.1 |
| CMake | 3.25 or newer | The AppImage needs CPack 4.2 or newer |
| Compiler | C++20 and C | MinGW-w64 15.1 on Windows, see below |
| Ninja | any | Not needed for iOS, which uses Xcode |
| Node.js | any | Only for the tests of the browser engine and of the connections in the browser |
| OpenSSL 3 | any | Only for the AppImage, which contains it |
| Perl, make | any | Only for Android, to build OpenSSL. The build machine has to run Linux or macOS |

**Windows:** The build stops with any compiler other than MinGW. The MSVC runtime is proprietary and must not be part of a GPL package.

## Desktop

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build
```

```bash
ctest --test-dir build --output-on-failure
```

Some tests do not run on every system. They are built everywhere, but listed as disabled where they cannot work, see `tests/CMakeLists.txt`:

- `app.presentation` and all `app.friend_*` except `app.friend_text` run only on Linux. Each of the two players needs a data folder, set with `XDG_DATA_HOME`, which Qt ignores on Windows and macOS.
- `engine.engine_updater` and `app.stockfish.stockfish_versions` do not run on Windows, because their versions of Stockfish are shell scripts.

The tests of the user interface never touch the settings and data of the user. On Windows and macOS, their data is in the folder that Qt keeps for tests (`qttest`).

On Windows, the tests of the user interface need `QT_QPA_FONTDIR` with the path of a folder that contains some fonts, for example copies of Arial and Segoe UI. Without a screen, Qt does not find those of Windows. The app itself needs no such setting.

The Windows version can also be built and tested on Linux with [Wine](https://www.winehq.org), using the compiler of the packages. Install Qt with `aqt install-qt windows desktop 6.12.1 win64_mingw` and `aqt install-tool windows desktop tools_mingw1510 qt.tools.win64_mingw1510`, and unpack CMake and Ninja for Windows. Put the `bin` folders of all of them into `WINEPATH`, then run the commands above with `wine` in front. Wine 11 needs some help:

- Configure with `-DCMAKE_RC_FLAGS=--use-temp-file`, otherwise `windres` cannot start the compiler.
- `cmd.exe` cannot run the nested command that builds Mbed TLS. In `build.ninja`, remove `cmd.exe /C "…"` around `POST_BUILD` and keep what is inside.
- Wine ignores variables with `QT_` from outside. Set them inside: `wine cmake -E env QT_QPA_FONTDIR=D:/fonts ctest --test-dir build --output-on-failure`.
- Lock files, links and refused connections do not behave as on Windows. `app.files`, `app.old_name_takeover`, `app.search`, `engine.archive`, `sources.chesscom.http_client`, `sources.search.game_search` and `sources.game_source` fail for that reason, and locks left by `app.files` disturb the tests after it.

What passes there can still fail on Windows, and the other way round.

If CMake does not find Qt, add `-DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/<kit>`.

| CMake option | Default | Meaning |
|---|---|---|
| `APP_VERSION` | `0.0.0` | Version of the app and its packages, set by the release workflow |
| `BUNDLE_STOCKFISH` | `ON` | Download Stockfish. `OFF` builds faster and offline, but without an engine and without packages |
| `STOCKFISH_EMBEDDED_TEST` | `ON` | On Linux, also build and test Stockfish as a library, as on iOS |
| `STOCKFISH_WEB_TEST` | empty | Browser variants to test with Node.js: `lite`, `full` or `"lite;full"` |
| `STOCKFISH_DOWNLOADS` | `<build>/downloads` | Folder for the downloaded archives, can be shared by several builds |
| `WEBRTC_DOWNLOADS` | `<build>/downloads` | The same for libdatachannel and its parts |

The first configuration downloads the official Stockfish for the target, about 80 MB, and for the browser variants the npm package, about 160 MB. `cmake/StockfishVersion.cmake` defines version and SHA-256 checksums. The build stops if a checksum is wrong.

Except for the browser, it also downloads the source code of libdatachannel, libjuice, usrsctp, plog and Mbed TLS, about 60 MB. `cmake/WebRtc.cmake` defines their versions and checksums. Compiling them takes about 45 seconds with four processors, once per build folder.

A failed download is tried again up to four times within about a minute, because servers sometimes refuse requests for a moment. After that, configuring stops and names the address and the reason. A wrong checksum stops it at once. Files that are already there with the right checksum are not loaded again.

Pictures of the user interface in all important window sizes, in light and dark, without opening a window. With `search`, `analysis`, `coach`, `desktop`, `stockfish`, `friend` or `presentation` as a second argument, only that part is included. Analysis and coach use the real Stockfish and need about a minute each:

```bash
cmake --build build --target screenshots
QT_QUICK_BACKEND=software build/tests/app/screenshots <folder>
```

The pictures of the README in `docs/images/` come from there as well, reduced to 256 colors. Renew them when the views they show change.

## Android, iOS and browser

These targets are cross-compiled. Use the `qt-cmake` of the target kit and pass the Qt of the build machine as `QT_HOST_PATH`.

| Target | Qt kit | Also required | Runs on |
|---|---|---|---|
| Android | `android_arm64_v8a` | NDK 30.0.16248370, platform `android-37.0`, JDK 21 | Android 10 or newer, arm64 |
| iOS | `ios_device` | macOS with Xcode | iPhone and iPad |
| Browser | `wasm_singlethread` | Emscripten 5.0.5 | Browsers with WebAssembly |

Android:

```bash
<Qt>/android_arm64_v8a/bin/qt-cmake -S . -B build-android -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DQT_HOST_PATH=<Qt>/gcc_64 -DANDROID_SDK_ROOT=<SDK> -DANDROID_NDK_ROOT=<NDK> \
  -DQT_ANDROID_DEPLOYMENT_TYPE=Debug
cmake --build build-android --target apk
```

Without `QT_ANDROID_DEPLOYMENT_TYPE=Debug` the APK stays unsigned and Android refuses to install it.

iOS, without a signature:

```bash
<Qt for iOS>/bin/qt-cmake -S . -B build-ios -G Xcode -DQT_HOST_PATH=<Qt>/macos
cmake --build build-ios --config Release --target OwlMate -- -sdk iphoneos CODE_SIGNING_ALLOWED=NO
```

Browser:

```bash
<Qt>/wasm_singlethread/bin/qt-cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DQT_HOST_PATH=<Qt>/gcc_64
cmake --build build-web
cmake --install build-web --prefix web
```

Serve the `web/` folder with any web server. Neither the single-threaded Qt nor Stockfish needs COOP or COEP headers.

## Packages

| Platform | File | Created by |
|---|---|---|
| Linux | `.AppImage`, x86_64, glibc 2.39 or newer | CPack |
| Windows | `.exe` installer, x64 | CPack with Inno Setup |
| macOS | `.dmg`, universal (Intel and Apple silicon) | CPack |
| Android | `.apk`, arm64 | Qt and Gradle |
| iOS | `.ipa`, unsigned | Xcode, zipped by the workflow |
| Browser | `.zip` | CMake install, zipped by the workflow |

For the desktop, run CPack after the build:

```bash
cpack --config build/CPackConfig.cmake -C Release -B dist
```

On Linux CPack also needs `appimagetool` and `patchelf`. For a universal macOS app, configure with `-DCMAKE_OSX_ARCHITECTURES="x86_64;arm64"`. With `-DCMAKE_OSX_DEPLOYMENT_TARGET=14.4`, the oldest version that Qt 6.12 supports, it also runs on systems older than the build machine. The kit for iOS sets its own minimum, iOS 18.

A package only offers the app for PGN files, it never makes it the default. To try the Linux entry without changing your own desktop, install into a folder of its own and point `XDG_DATA_HOME`, `XDG_CONFIG_HOME` and `XDG_CACHE_HOME` to it before calling `update-desktop-database` and `gio launch`.

A Qt from the Linux distribution (prefix `/usr`) is not bundled. Use the Qt from qt.io for packages that should run elsewhere.

## Continuous integration

| Workflow | Runs | Does |
|---|---|---|
| `ci.yml` | on pull requests that are not drafts | Checks branch name and title, searches for credentials, runs `scripts/check.sh` unless only documentation changed. Tests Stockfish as a library and in the browser variant only if the change concerns the engine. Reuses compiled files with ccache, see below |
| `build.yml` | manually, only from `main` | Builds test packages for the selected platform, kept for three days |
| `release.yml` | manually, only from `main` | Builds the packages for all platforms and publishes them as a new version |

Run the same checks locally before pushing. Arguments are passed on to CMake:

```bash
scripts/check.sh
```

The CI installs only the system libraries needed for compiling and for tests without a screen, see `.github/actions/qt/action.yml`. A pull request can use its own caches and those of `main`. Because nothing runs on `main` by itself, start **Actions → CI → Run workflow** there after larger changes, so that the first run of new pull requests is fast as well.

Pull requests never build packages. To start a build, open **Actions → Build packages → Run workflow** and select a platform, or use the command line:

```bash
gh workflow run build.yml -f platform=linux
```

Platforms are `linux`, `windows`, `macos`, `android`, `ios`, `web` and `all`.

Branches are named `feature/…`, `fix/…`, `chore/…` or `docs/…`.

Titles of pull requests follow [Conventional Commits](https://www.conventionalcommits.org). They become the commit message and determine the next version:

| Title | Next version |
|---|---|
| `feat:` | minor |
| `fix:`, `perf:` | patch |
| with `!`, before 1.0.0 | minor |
| with `!`, from 1.0.0 on | major |
| anything else | no release |

A release signs the APK with the key from these repository secrets: `ANDROID_KEYSTORE_BASE64`, `ANDROID_KEYSTORE_PASSWORD` and `ANDROID_KEY_ALIAS`. Keystore and key share one password. Without them, the release is published without an APK and shows a warning, because an APK with a debug signature could not be updated later by a signed one.

With the option `skip_windows`, a release has no installer for Windows. All other systems have to build and pass their tests, otherwise nothing is published.

After publishing, the release removes the packages of its run from the artifact storage. GitHub Free includes only 500 MB for artifacts. Test packages from "Build packages" are deleted after three days.

Optional check before every push for credentials and for commit addresses other than GitHub's noreply addresses:

```bash
git config core.hooksPath .githooks
```
