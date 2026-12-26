# Architecture

OwlMate is one native Qt application. All platforms share the C++ code and the QML user interface.

## Modules

| Folder | Contents |
|---|---|
| `app/` | Application: QML user interface in `qml/`, C++ in `src/` |
| `core/` | Chess logic: positions, moves, games, FEN, PGN, the evaluation of moves and the reasons behind it. Plain C++ without Qt |
| `engine/` | Chess engine: interface `Engine` and one implementation per kind of platform |
| `sources/` | Where games come from: Chess.com, links, PGN and FEN |
| `room/` | Games against a friend: host, participants, protocol, fair play checks. Without network and user interface |
| `connections/` | Connections between the apps for a room: WebRTC, the exchange before it, and one within the app |
| `tests/` | Tests, structured like the modules |
| `packaging/` | One folder per platform with everything that is only needed for packages |
| `cmake/` | Shared CMake modules |
| `scripts/` | Scripts for generated files |
| `assets/` | Icons, pieces, backgrounds and the example game |
| `licenses/` | License texts that are part of every package |

```mermaid
flowchart LR
  main[main.cpp] --> ui[OwlMateUi]
  engineTests[tests/engine] --> engine[OwlMateEngine]
  sourcesTests[tests/sources] --> sources[OwlMateSources]
  sources --> core
  sources --> network[Qt Network]
  roomTests[tests/room] --> room[OwlMateRoom]
  room --> core
  room --> qtCore
  connectionsTests[tests/connections] --> connections[OwlMateConnections]
  connections --> room
  connections --> network
  connections -. not in the browser .-> webrtc[libdatachannel]
  ui --> sources
  ui --> connections
  engine --> qtCore[Qt Core]
  ui -. desktop .-> update[OwlMateEngineUpdate]
  update --> engine
  update --> network
  tests[tests/app] --> ui
  ui --> qt[Qt Quick, Qt Svg]
  ui --> core
  ui --> engine
  coreTests[tests/core] --> core[OwlMateCore]
  core --> chess[chess-library]
```

`OwlMateUi` is a static library with the QML module `OwlMate`. The executable only adds `main()`. Because of this, the tests load exactly the same window as the app.

### User interface

`app/src/` calculates, `app/qml/` displays. Both have one folder per topic, for example `board/`, `load/` and `settings/`. QML reaches the C++ side through singletons of the module `OwlMate`:

| Singleton | Responsible for |
|---|---|
| `GameSession` | The game on the board: position, navigation, moves tried out, drawings |
| `GameLoader`, `GameSaver` | Games from text, file, clipboard and Chess.com, and back to PGN |
| `FriendGame`, `FriendGameArchive`, `StunSetting` | A game against a friend from the invitation to the end, the files of finished ones, and the setting for the direct connection |
| `SessionKeeper` | Stores games, place and view on phones and brings them back at the next start |
| `RecentGames` | Files and games from Chess.com that were opened last. Only used on the desktop |
| `PlayerSearch` | Search for the games of a player: results, progress, messages, filter |
| `GameAnalysis`, `AnalysisSettings` | Analysis of the game and of the position on the board, and its settings |
| `StockfishVersions` | Search for new versions of Stockfish, their installation and removal. Only part of the desktop app |
| `Appearance`, `PieceSets`, `WindowPlacement` | Settings, stored with `QSettings` |
| `Coach`, `BestMove` | What the coach says about the move on the board, and the arrow for the best move |
| `MovePreview` | Small board with the position after a move of a line |
| `MoveClasses` (QML) | Name and symbol of every class of moves |
| `Theme` (QML) | All colors, sizes and durations. Components contain none of their own |

```mermaid
flowchart LR
  input[text, file, clipboard] --> loader[GameLoader]
  loader <--> source[GameSource]
  source --> search[GameSearch]
  search --> playerSearch[PlayerSearch, SearchResults]
  playerSearch --> searchQml[qml/search]
  searchQml -- chosen game --> loader
  loader -- setGame --> session[GameSession]
  session --> board[BoardModel, BoardDrawing]
  session --> moves[MoveListModel]
  board --> boardQml[qml/board]
  moves --> analysisQml[qml/analysis]
```

- **Loading a game:** Everything ends in `GameSession::setGame(core::Game)`. Text, files, the clipboard, links and results of the search all go through `GameLoader`, which owns the only `GameSource`. A file is never sent anywhere, only PGN and FEN in it are read.
- **Search:** `PlayerSearch` turns the state of `GameSearch` into texts, and `SearchResults` makes the texts of a row only when it is shown. The page of the results stays alive in the background, so the list keeps its position while a game is analyzed. The most common filters are always in view and take effect at once, the name of the opponent after a short pause in typing. The sheet with all filters shows the same state, but only applies it with its button. With little space, the filters scroll away with the list.
- **Waiting for a game:** While a linked game or a result of the search is fetched, `LoadingNotice` in the panel offers to stop, in every view. A new game, or the question before it, ends the request.
- **Side of the board:** A game from the search, or a link with a given username, turns the board to the side of that player. Every other game keeps the side the user has chosen.
- **Going back** from a game that was opened from the search leads to the list once, then to the input and to the board. Otherwise the back gesture of Android could never leave the app. All ways back end in `goBack()` of `Main.qml`, see [Phones](#phones).
- **Names searched last** are stored with `QSettings`, at most five, and only if the player exists.
- **Game against a friend:** `GameSession::beginLive()` puts it on the same board. Then `isLive()` is true, and a move goes to `FriendGame` instead of becoming a move that was tried out. See [Playing against a friend](#playing-against-a-friend).
- **Unsaved moves:** `GameSession` knows whether the user tried out moves that are not saved. In that case `setGame()` keeps the new game waiting, and the window asks. `confirmReplacement()` or `cancelReplacement()` ends the wait. Closing the window asks as well. Whoever hears that the wait is over already sees the game that stays on the board, after settling as well as after cancelling.
- **Themes:** `settings/theme_catalog.cpp` is the only list of themes. An entry has the colors of board, accent and areas in light and dark, a set of pieces and a motif from `assets/backdrops/`. Weaker texts and lines are calculated from them. `Appearance` stores the theme and, separately, board, pieces and accent, which the user can change afterwards.
- **Moves on the board** go through `Game::explore()`. They never change the played moves.
- **Layout:** `Main.qml` positions three permanent parts: navigation, board and panel. Turning a phone or resizing the window therefore keeps every state. The limits are 980 and 1120 pixels, divided by the text size. A window that is wider than high and lower than 500 pixels counts as a lying phone.
- **Commands:** `menu/Commands.qml` defines every action once, with text, icon and shortcut. Menu and buttons only refer to it. `tst_menu` fails if a command is missing in the menu or shares its shortcut. While a text field has the focus, single keys belong to it.
- **Texts** are German in the source code, wrapped in `qsTr()`, `tr()` or `translate()`. Names and comments from games are always shown as plain text, never as markup.
- **Pieces** are drawn by an image provider in the exact size of the screen pixels. A set consists of twelve files named `wK`, `wQ`, `wR`, `wB`, `wN`, `wP` and the same with `b`. Imported SVG files are checked first, because Qt Svg would load local files they refer to. An imported set is copied into the app data, in the browser into the settings.

| Platform | Difference in the user interface |
|---|---|
| macOS | Menu at the top of the screen. The entries for settings and quitting are in the menu of the app |
| Linux, Windows | Menu in the window, also in the narrowest one |
| Android, iOS | No menu, own pieces are chosen as twelve files instead of a folder. Games, place and view come back at every start, so closing the app does not ask about unsaved moves, see [Phones](#phones) |
| iOS | No dialog for saving, the PGN can be copied. A swipe from the left edge goes back |
| Browser | Saving is a download, own pieces are chosen as twelve files. Closing the tab does not ask about unsaved moves |

### Desktop integration

```mermaid
flowchart LR
  dialog[dialog, drag and drop] --> loadFile["GameLoader::loadFile()"]
  argument["argument (Linux, Windows)"] --> openArguments["openArguments()"] --> loadFile
  event["QFileOpenEvent (macOS)"] --> listener[FileOpenListener] --> loadFile
  menu[opened last] --> recent[RecentGames] --> loadFile
  loadFile --> lock{game against a friend?} -- no --> source[GameSource]
```

- **One window per file:** On Linux and Windows, every double click starts the app once more, with a window of its own. So a file never touches moves in another window, two games can be compared, and no program has to talk to another one. The title names the file, with "(geändert)" while moves are not saved. macOS always hands the file to the running app, which then asks about unsaved moves like for every other game.
- **Shared by all windows:** settings, the list of games opened last, the versions of Stockfish. Whoever changes the list reads it again before. The window that is closed last decides about size and position.
- **Saving** never destroys anything without asking. "Speichern" replaces a file only if it is certain that nothing in it is lost. Otherwise it explains the reason and offers another name:

| What is found | When | Overwriting is offered |
|---|---|---|
| Several games, no `.pgn`, not UTF-8, not completely readable | reading, `saveObstacle()` | no |
| Something that `writePgn()` leaves out, for example lines with `%` or a header that exists twice | reading, `core::keepsEverything()` compares the file with what would be written | no |
| Another program or window has changed the file | saving, `GameSaver::overwriteProblem()` compares the fingerprint | yes |

  The new content replaces the old one at once with `QSaveFile`, so a failure leaves the old file as it was.
- **Game and file belong together:** `GameSession` holds both, and `setGame()` takes both. While a game waits for the decision about unsaved moves, its file waits with it, so no other command can separate them. `GameLoader::confirmReplacement()` reads the file again if it has changed in the meantime, for example because the moves were just saved into it. While a question or a dialog is open, all commands that change the game or its file are disabled.
- **Unsaved games:** Several can be there at once. `GameSession` keeps those that something else covers in `covered_`. Whatever would lose some of them is an intention (`GameSession::Intention`: load, analyze, leave the room, quit). It brings them on the board one after the other, each with a question. Only after the last answer does it happen, with `settled()`. Cancelling at any point puts every game back, also those that were already given up. There is only one intention at a time, and a later one, such as closing the window, begins with all questions again. `tst_unsaved_games` tries out the orders of these steps.
- **Opened last:** at most eight, stored with `QSettings`. Games from Chess.com are stored as a link with the name of one player, so nobody has to be asked again. Files with the same name in folders with the same name are shown with their whole path. A file that is gone is explained and removed from the list.
- **Only files:** Folders, pipes and devices are refused, because reading them might never end.
- **Drag and drop:** `GameLoader::dropProblem()` says why something cannot be dropped, for example several files or a picture. The window shows the reason, and the system shows that a drop is not possible. Browsers reveal the content only after the drop, so there it is checked while loading.
- **Lock:** During a game against a friend, `GameLoader` refuses every way to another game and explains it, in all windows. See [below](#the-lock).
- **Window:** `WindowPlacement` stores the normal area and whether the window was maximized or full screen. If the screens no longer show the whole area with its title bar, it is moved and made smaller. Wayland does not tell windows their position, so there only the size returns.

| Platform | How the package offers the app for `.pgn` |
|---|---|
| Linux | `MimeType` in the `.desktop` file. The type `application/vnd.chess-pgn` itself is part of shared-mime-info |
| Windows | `packaging/windows/file-types.iss` adds an entry for "Open with" and for the settings of the default apps. It never changes the default, and the uninstaller removes everything |
| macOS | `CFBundleDocumentTypes` in `packaging/macos/Info.plist.in`, with the rank `Alternate`, so another default app stays |

### Phones

`loadWindow()` gets to know whether the app runs on a phone, so the tests on Linux can behave like one.

```mermaid
flowchart LR
  other[another app] -- intent --> activity[OwlMateActivity, IncomingIntents] --> incoming[IncomingGames]
  ios["QFileOpenEvent (iOS)"] --> listener[FileOpenListener]
  incoming -- text --> loadText["GameLoader::loadText()"]
  incoming -- file --> finishFile["awaitFile(), finishFile()"]
  listener -- copy in the inbox --> loadContent["loadContent()"]
  finishFile --> loadContent --> lock{game against a friend?} -- no --> source[GameSource]
  loadText --> lock
```

#### Files and texts of other apps

- **Android:** `packaging/android/AndroidManifest.xml` offers the app for "Open with" and "Share" and explains the choice of the types. Android itself calls a `.pgn` file `application/x-chess-pgn`. `OwlMateActivity` is derived from the activity of Qt. It passes every intent on once: not again when Android makes the activity anew or the user comes back with the list of recent apps. Qt only gets to see an empty one, because it reads extras, and those of a stranger can crash it.
- **One instance:** The launch mode `singleTask` leads every intent to the running app. With the one of Qt's template, other apps would start the activity a second time, and Qt then restarts the whole process.
- **Any app can send anything.** `IncomingGames` decides in C++, where the tests reach it: only addresses with `content://`, never of the provider of this app, everything else is refused with a reason. Java only takes the parts out of the intent and survives wrong types. It reads files in a thread of their own, so a slow provider only delays its own file, which `LoadingNotice` shows and can stop. Whatever is loaded meanwhile replaces it. The limit for the size is the one of every other file. At most three files are read at the same time, because an app that never delivers keeps a thread and memory.
- **iOS** hands over a copy in the folder `Documents/Inbox` of the app, or in one directly below the temporary folder whose name ends with `-Inbox`. `FileOpenListener` reads and deletes it. It exists before the window, because the file that starts the app may come while the window is being made.
- **Name:** Both only lend a file. `GameFile::name` holds the name that the other app states, cleaned by `receivedFileName()`. It is shown and suggested when saving, but there is nothing to write back to.
- **Lock and questions:** Everything goes through `GameLoader`, so during a game against a friend nothing is loaded, and not even read. A copy from iOS is deleted all the same. Texts from a friend are recognized as always.

#### The whole display

- **Window:** On phones, `Main.qml` sets `Qt.ExpandedClientAreaHint`. Without it, Qt makes the window smaller, and empty strips stay beside the camera and the bars of the system. `Qt.NoTitleBarBackgroundHint` has no effect on phones.
- **Contents stay inside:** The padding of `ApplicationWindow` follows `SafeArea.margins`, at the bottom also the keyboard. Everything in the window is placed inside of it. Popups lie above the window, so they are derived from `WindowPopup` and only use its `space`.
- **Colors reach the edges:** `Backdrop`, the surface of `NavigationBar` and the sheet of the filter are larger than their contents. Dimming covers the whole window anyway.
- **Status bar:** `Appearance` passes its mode to `QStyleHints::setColorScheme()`. Then the system chooses light or dark symbols. The window of a theme is light in the light mode and dark in the dark one, `tst_themes` checks that. On Android, Qt does not reset the symbols when the mode of the system applies again, so `Appearance` asks for the present scheme once. `OwlMateActivity` switches off the strip that Android lays behind its three buttons. Android only draws them light if the background of the activity is dark, so `matchActivityBackground()` keeps it in the color of the window.
- **Start:** The margins arrive after the window. Until then, only the background is visible, at most 0.3 seconds, so nothing jumps.
- **Tests:** `tst_edges` simulates the margins with `SafeArea.additionalMargins`.

#### Going back

`topLayer` in `Main.qml` names the one thing that a way back closes now: preview board, question, filter, choice of a piece, choice of a game, page, overview, drawing mode. `goBack()` closes exactly that. The gesture of Android, the swipe on the iPhone, Escape and the buttons of the pages all use it. A new layer needs a name there, its place in the order, a case in `goBack()` and a row in `tst_back`.

- **Android:** Apps for Android 16 and newer no longer get the back key. With `enableOnBackInvokedCallback` in the manifest, Qt registers a callback for the gesture and turns it into the key again. It closes the keyboard first. If nobody uses the key, Qt puts the app into the background without closing it. So with nothing left, the gesture leaves the app and nothing ends. During a game against a friend, the app asks first.
- **iPhone:** `EdgeSwipe` watches the touches of the window. A finger that begins at the left edge of the display, not of the contents, and clearly moves to the right belongs to it from then on, and everything else is cancelled, so no button is clicked. Drags that begin on an item with the property `ownsSideDrags`, the board and the graph, never count, unless a question lies over them. Every page, sheet and question has a button for going back as well.

#### Background and return

- **Analysis:** It pauses as soon as the app is not active any more, also behind a notification or the question for a permission, and continues afterwards. That has to be so early: from this moment on, Qt on Android delivers no timers and no data of other processes, and soon stops its event loop.
- **Presentation:** pauses only when the app is really gone from the screen, because the other player would see every short interruption.
- **The app stays alive:** Nothing changes. `FriendGame` wakes up the timers and the connection, see [Rooms](#rooms).
- **The app is closed:** `SessionKeeper` stores the games with moves, variations, place, file name and whether they are saved, those that wait below, the view and the side of the board. That happens half a second after a change and at once when the app stops being active. At every start, everything comes back. An analysis does not begin by itself.
- **File:** `last-session.json` in the data folder, written at once with `QSaveFile`, readable only by the app, at most 16 MiB, with a checksum.
- **Not everything comes back:** A game that cannot be read does not affect the others, and an unknown place becomes the start of the game. Before anything new is stored, the old file is put aside as `last-session.aside-<number>.json`, a name that no other file there has. If that fails, `store()` stores nothing and says so, and quitting asks as on the desktop. A message offers to open the games that can be found in these files, as unsaved ones. It depends on the files that are there, and only the ones that the user has dismissed are remembered, so nothing gets lost in silence if the app ends in between. Without a file aside, closing it only counts until the next start. Files that are certain to contain nothing unsaved are limited to a few, all others stay until the user deletes them.
- **Games that were put aside:** As long as there are such files, the view for loading has an entry for them (`LostGames.qml`), also after the message was closed. It opens the games like the message does, and deletes the files for good after a question. If there is no game in them, it only offers to delete them. If one cannot be read at the moment, it says so and does not offer that. The files are read when the entry is visible and not at the start, because one of them may be the reason for a crash. Deleting also forgets that the message was dismissed, because the next file may get the same name. The question closes when a game against a friend begins.
- **Crashes:** `last-session.starts` counts starts that have not lasted five seconds. After two of them, the file is not used any more, but put aside. Leaving the app counts as success. If the number cannot be stored, the games come back all the same.
- **Game against a friend:** `SeatStore` keeps the running game and comes first. Then the stored games are only put below it, so the lock is on from the first moment, and nothing of them is visible. When such a game ends, `SessionKeeper` stores it before its seat is deleted.
- **Quitting** asks about unsaved moves only if storing fails.
- **Lock files of windows** are deleted at the start on a phone, because no other window can exist. Their process numbers could belong to another app by now, and the app would stay locked.

#### Permission for the local network

Android 17 and iOS ask the user before an app may reach devices in the same network. Without it, a direct connection to a friend at home fails. On Android, `askForLocalNetwork()` asks when a room is opened or joined, on iOS the system does it with the text in `packaging/ios/Info.plist.in`.

### Playing against a friend

`FriendGame` in `app/src/friend/` is all that the user interface knows about a game against a friend: a state, texts and numbers to show, and what the player can do. It holds the `room::Participant`, decides about the lock, and puts the game on the board of `GameSession`. `app/qml/friend/` has one page for each part of the way.

```mermaid
stateDiagram-v2
  Lobby --> Inviting: create a room
  Inviting --> Connecting: enter the answer
  Connecting --> Waiting: connected
  Lobby --> Answering: enter an invitation
  Answering --> Invited: connected
  Invited --> Waiting: join
  Waiting --> Playing: both are there
  Playing --> Over: end of the game
  Over --> Playing: rematch
  Returning --> Playing: guest after a restart of the app
  RoomLost --> Over: host after a restart of the app
```

`Elsewhere` means that another window plays.

- **Before joining,** the guest sees the time control and what the checks do. That comes from the greeting of the host, so it is known once the apps are connected, not from the text of the invitation.
- **Texts in other places:** `GameLoader` hands every pasted or dropped text that `RoomWays::recognizes()` to `FriendGame`, also during a game, because the friend may have sent another invitation.
- **Board:** The own color is at the bottom. Going back through the moves changes nothing, and the clocks go on. The game that was on the board before comes back afterwards only if it has unsaved moves (`coversMoves()`), otherwise the finished one takes its place. If another window has crashed and this one takes over its game, an unsaved finished game waits in the same way.
- **After the end,** the game can be opened in the analysis like any other. If it has no result, for example because the friend has disappeared, `core::Game::markAbandoned()` says that nobody will go on with it. It counts as finished then, so classes and coach are available, and the PGN keeps that in the header `Termination`.
- **Report of the fair play checks:** the numbers of `FairPlayReport` in words, without a conclusion. Slow answers are not mentioned.
- **Room is full:** For up to 20 seconds, `FriendGame` tries again by itself, because the host may not know yet that the old connection of this player is gone.
- **Resigning without a connection** is remembered, also in the stored seat, and sent after every interruption until the host has ended the game. The player cannot move any more, but the app stays locked, because the game is not over yet.
- **Leaving:** Closing the window during a game asks first. The room and its connections are closed half a second later, so that the friend still learns about it.

#### Keeping the games

Before the first room, `FriendGame` asks once whether the app keeps finished games. `FriendGameArchive` stores the answer and writes the files. A switch in `FriendSettingsPage.qml` changes it, and resetting the settings leads to the question again.

- **Switched on:** Every game with at least one move is written the moment it ends in this app, for whatever reason, as a file of its own in the folder `friend-games` of the app data. It counts as saved and appears in the list of games opened last.
- **Never twice, never half:** The file is written at once with `QSaveFile`, before the stored seat is deleted. After a crash in between, the app comes back to the end of the same game and recognizes the file by names, date and time of the beginning, which the stored seat keeps from the first moment. That alone is not enough: the file must also contain all of the moves, and the result if there is one. Otherwise the game gets another file.
- **Switched off, or writing fails:** The game counts as unsaved. The usual question comes before quitting, before another game is loaded, and before leaving the room if the game would disappear from the board. A rematch does not ask. Only if writing has failed, the last game waits below the new one, because the user wanted to keep it.
- **Saved by hand during the game:** Every later move and the end mark the game as changed.
- **Phones and browsers** have neither the question nor the switch: they have no list of games opened last, and a page in the browser forgets its files. There the game is saved by hand.

#### Another way into a room

```mermaid
flowchart LR
  qml[qml/friend] --> friendGame[FriendGame]
  friendGame --> participant[room::Participant]
  friendGame -- RoomWay --> direct["friend/direct/: texts, WebRTC, RoomHost"]
  loadWindow["loadWindow(rooms)"] -- RoomWays --> friendGame
```

`RoomWay` is how a player gets into a room, as far as the players notice it: the steps with their texts (`RoomStep`), something to pass on, something to enter, and a connection for the participant. `ConnectPage.qml` shows whatever steps there are. It hides how the apps find each other, how they are connected, and where the host runs. `directRooms()` is the only implementation, and the default value of `rooms` in `application.h` is the only place that names it.

A short code or a server is another class derived from `RoomWay` for each side, and a function that returns `RoomWays`, with the label for the field in the lobby. If nothing has to come back from the friend, there is no step for it, and `expectsText()` is false. Settings of the connection are a component that `RoomWays::settings` names. The settings page shows it, so nothing else has to know it. For the direct connection, that is `DirectSettings.qml` with `StunSetting`.

Only a way that can make another invitation has `canRenew()`, and only then is there a button for it.

One thing still assumes that the host runs in the app of the creator: after a restart, `FriendGame::resume()` counts the room of the creator as lost. With a host on a server, the creator could come back like the friend. That needs a change there and in the texts that say that the room was in this app (state `RoomLost`, `leave()`, `FriendQuestion.qml`).

`tests/app/friend/memory_rooms.h` is such a second way: a short code, no answer and no settings. `tst_friend_game` plays through the same user interface with it.

#### Presenting a game

`Presentation` in `app/src/presentation/` connects `room/presentation/` with the board and the analysis.

- **Starting:** „Gemeinsam analysieren“ on the page after the game, or „Präsentieren …“ for a loaded finished game. The latter creates a presentation room the same way as a game: same `RoomWay`, same invitation texts. It is refused while this app plays against a friend, while it is in another room, and for open games and single positions.
- **The game on the board:** When a presentation begins, the starter's app puts the presented game back on the board if another one is there, with the usual question about unsaved moves. The source starts its analysis only when the game is on the board. If the user keeps the other game, the presentation ends with a note. Later, another game on the board ends it as well.
- **Leader:** navigates, tries moves and draws as usual. `Presentation` sends the place and the marks after every change that differs from the last view sent.
- **Follower:** `GameSession::setSteered()` blocks navigation and moves, and freezes the drawing, so the drawing mode is off. `GameSession::showShared()` puts the leader's view on the board without lifting that. Only the newest view of a turn of the event loop is shown. The views add at most 4500 moves to the game, counted for as long as the same game is on the board, also over several presentations, because `core::Game` cannot remove any and the moves of the follower may lead through them; beyond that the presentation ends with a note. „Umsehen“ lifts the steering, „Folgen“ jumps back. The board follows only while both apps are in the room.
- **Analysis:** `GameAnalysis::setShared()` stops the own engine for the game, for the board or both, and `takeShared()` takes results of the other app. During a game against a friend it only records that, so the analysis works again after a rematch. The source sends every result of the game as soon as it has it. The leader sends the results for the board. Results for the board wait while the follower looks around, without looking up their positions, and until the leader has shown their position. The newest one for each position is kept, at most 4096.
- **Guest of a presentation room:** gets the game with `GameSession::receiveGame()`, as an unsaved game of the friend, so the usual questions before losing it apply. Cancelling that question leaves the room, cancelling the question for another game does not. When the presentation ends, both apps leave the room. Whoever leaves on their own sees no note.
- **Host of a presentation room:** begins the presentation again when the friend is back after a long absence.
- **Background:** The leader pauses the presentation when the app is suspended or hidden. After every change of the audience it sends the current value again.
- **After a game:** „Gemeinsam analysieren“ is only offered if both players in the room have played the last game there. Otherwise the page after the game says that „Präsentieren …“ in a new room works.
- **Bar:** `PresentationBar` sits at the top of the panel in `Main.qml`, once, in every view, and never during a game against a friend. A presentation that ends because a new game begins leaves no note. The status stays in view, the text above the buttons scrolls with large text. The buttons have short labels in one row and the full name for screen readers.

#### The lock

`FriendGameLock` calls `GameAnalysis::setLocked()`, which everything that helps depends on: engines, evaluation, coach, arrows, preview, versions of Stockfish, loading, and moves that are tried out. The lock is on in every window as long as `Participant::isPlaying()` is true in one of them.

| Situation | What happens |
|---|---|
| Game in this window | Locked with the first message of the host about the game, unlocked with the one about its end |
| Game in another window | Every window that plays holds a lock file (`RunningGame`). All others look at these files every second, and before they load anything. A lock file belongs to a process, so neither a crash nor a damaged file locks anything |
| New window during a game | `loadWindow()` starts `FriendGame` before the window exists, so it is locked from the beginning |
| Two windows, one seat | A second lock file allows a room in one window only |
| Data folder that cannot be written | No room at all, because other windows would not know about the game. The app says so |
| Crash or restart of the guest | `SeatStore` keeps the access to the seat, the color and the moves during the game. The app is locked at once and waits for another invitation to the same room. After 5:15 minutes the participant gives up, or the player leaves |
| Crash or restart of the host | The room is gone, so there is no way back. The app is locked until the player ends the game |
| Crash while another window is open | That window takes over the seat |
| Phone closes the app | Like a restart. Other stored games come back only below, see [Phones](#phones) |
| "Open with", "Share" | `GameLoader` refuses it like every other way |
| Same seat on another device | `OpenedElsewhere`: the lock stays, the seat can only be brought back |

- **No game without a stored seat:** `FriendGame` tries out whether there is space before a room for a game is opened or joined, and otherwise says what to do. A presentation has no seat. After a restart nothing is asked, because the seat is there already. If the seat cannot be stored when the game begins, it ends before the first move. Later, the game goes on, and every change tries again.
- **Order:** The lock file comes before the stored access and goes after it. So a stored access without a lock file always means a crash, and nothing becomes free in between. A damaged one is deleted.
- **Stored access:** the file `friend-game.json` in the data folder of the app. Only the user can read it, and it is deleted as soon as the game is over. It never appears in a log. In the browser it is part of the settings of the page, and two tabs do not know about each other.
- **Fair play checks** get the state of the lock, and from `ForegroundWatch` how often and how long the app was not in front. That is everything they learn about the app. The time that the device is asleep does not count (`TimeSource::awake()`).

### Chess logic

`OwlMateCore` is a static library in the namespace `core`. Code includes its headers as `core/<folder>/<file>.h`.

- **Position:** `Position` is immutable and always valid. It can only come from the starting position, from `readFen()` or from a legal move.
- **Game:** `Game` is a tree of moves. The main line holds the played moves, all other moves are analysis. `Game::isFinished()` only considers the result and the played moves. A game without a result is finished as well if its header `Termination` is `abandoned`.
- **Errors:** Reading functions report errors as enums, never as exceptions or texts. PGN issues also contain the game, line and column.
- **PGN from strangers:** `readPgn()` needs linear time and no recursion. It accepts at most 32 MiB and 500,000 games, moves, headers and issues combined.
- **chess-library:** Move generation comes from [chess-library](https://github.com/Disservin/chess-library). CMake downloads the header of a fixed commit and verifies its SHA-256 checksum (`cmake/DownloadPinned.cmake`), so the first configuration needs a network connection. Only `core/rules/position.cpp` includes it.

Limits:

- Only standard chess. Chess960 and other variants are rejected.
- PGN must be UTF-8.
- Dead positions are only detected by material, not by locked pawns.
- Positions that no move can lead to are rejected if the library could not handle them, for example a check by two knights.

### Evaluation of moves

`core/evaluation/` turns scores of an engine into the class of a move and the accuracy of a player. It does not know where the scores come from.

**Expected points** say how many points a player can expect, from 0 to 1. The loss of a move is the difference before and after it. [Chess.com](https://support.chess.com/en/articles/8572705) describes this model, but not its formula. We use the logistic curve of Lichess, `1 / (1 + exp(-k * centipawns))`:

- Without a rating, `k` is 0.00368208. Lichess fitted it to games of players above 2300 ([source](https://github.com/lichess-org/lila/pull/11148)).
- With a rating, `k` grows linearly from 0.002 at 1000 to that value at 2300, and on to at most 0.0038. The source names the two limits. The rating of 1000 for the lower one is our assumption.
- Mate is always 0 or 1. A slower mate therefore loses nothing, and a missed mate costs as much as the position is worse than a certain win.

| Class | Rule, the first one that applies counts |
|---|---|
| Best | Checkmate on the board |
| Theory | The position is in the opening list, and the move is not a blunder |
| Brilliant | Loses at most 0.02 and offers a piece. Afterwards the player has at least 0.45. Without this move the player would not already be completely winning |
| Great | The first choice of the engine, all other moves lose more than 0.10. The player has at least 0.45, but would not already be completely winning without this move. The only legal move, recaptures and captures that simply win material do not count |
| Best | The first choice of the engine, or an equally fast mate |
| Miss | The opponent has just lost more than 0.10, which gave the player at least 0.70. The move loses more than 0.10 of that and falls below 0.70, but ends at most 0.10 below the position before the mistake |
| Excellent, good, inaccuracy, mistake, blunder | Loses at most 0.02, 0.05, 0.10, 0.20, or more |

The thresholds of the last row are published by Chess.com. For brilliant, great and miss it only publishes descriptions, so their numbers are our own. A player is **completely winning** with 0.90 or with six pawns, whichever is reached first. For weak players 0.90 alone would take eleven pawns.

A move **offers a piece** if the opponent can win material by captures alone, and

- the player loses more than the pawns gained in return, and at least the difference between a rook and a minor piece,
- another legal move would have avoided that,
- the offer is real: if the opponent takes the offered piece at once in the engine's line, the player does not have the material back after nine half-moves. If the opponent takes a smaller piece instead, the offer stays real. All of this does not matter if the line leads to mate.

A pawn that the opponent may promote is not an offered piece.

**Accuracy** follows [Lichess](https://github.com/lichess-org/lila/blob/a4c507bdc016eb3a74fdec4f8d8418fa16cdf0ba/modules/analyse/src/main/AccuracyPercent.scala), including the weights for volatile phases and the harmonic mean. The rating does not matter. Chess.com keeps its own formula secret. In 64 games by strong players, our values differed by 3.6 points on average, without a bias. A single blunder in a short game can lower ours much more.

**Openings** come from [chess-openings](https://github.com/lichess-org/chess-openings). CMake downloads the list of a fixed commit, verifies its checksums and compiles it in. Openings are looked up by position, so the order of moves does not matter. The table is built when it is first needed.

### Analysis of a game

`GameAnalysis` follows `GameSession` and lets Stockfish evaluate every position of the main line with two variations. `AnalyzerPool` below it searches several positions at the same time and has the cache. For each engine it uses a `PositionAnalyzer`, which handles start and crash.

- **Same game, same result:** Classes, scores and accuracy only depend on the game, the level and the version of Stockfish. They come from their own searches: always the same number of nodes, one thread, a hash of 16 MB, and Stockfish forgets everything before each of them (`ucinewgame`). Neither the device nor its load, the number of engines, the order or an interruption changes anything. See [below](#why-the-results-are-reproducible).
- **Two kinds of searches:** All other positions on the board, such as moves that were tried out, more than two variations or a plain FEN, get all threads for a short time instead. Their results vary a little and are only used for the board, never for the game.
- **Several engines:** The threads of the settings are the number of positions of the game that are searched at the same time, as long as the memory has 16 MB for each. On iOS and in the browser there is only one engine. The others start once the first one has shown that it works and all results from the cache are taken over, and end with the analysis. While they are busy, a search for the board only gets the threads and the memory that they leave over.
- **Order:** The position on the board always goes first, then the game follows backwards. Moves that were only tried out are evaluated during and after the analysis, or always if the variations are switched on. An interrupted position is searched again.
- **Class of a move:** Needs the positions before and after it and the one before the opponent's move. As soon as these three are evaluated, the class appears, and it does not change any more.
- **Finished games only:** Classes and accuracy exist only if `core::Game::isFinished()` is true. The functions in `core/` check that themselves.
- **Lock:** `GameAnalysis::setLocked(true)` is for games against a friend. It also stops moves from being tried out. It ends all engines and removes all results. Nothing arrives from them any more, but the user interface does not wait until the processes are gone. Whoever does not exit within a second is killed. Only quitting the app waits, for all of them together. `AnalyzerPool` is the only place that creates engines, apart from the [trial of a new version](#versions-of-stockfish), and it refuses every search while it is locked. QML can only read the lock. It then removes everything about the evaluation, including the menu, and switches off the commands.
- **Failures:** After a crash the engine restarts and repeats its position, at most twice in a row. If another engine than the first one then still fails, the analysis goes on with fewer, for example because the memory is not enough for all. If the first one fails, the state is `Failed`, and `start()` tries again. A search that does not reach its number of nodes in a very generous time counts as a crash, and its result is dropped. If only a move that was tried out fails, the state stays, `errorText` explains it, and `retry()` tries again.
- **Another level or engine:** A running analysis begins again. Results that are complete or paused stay, `outdated` is true, and only `start()` replaces them.
- **An added version that no longer starts:** `AnalysisSettings::fallBack()` chooses the bundled one again and explains that in `notice`. A running analysis begins again, a finished one keeps its results. The same happens if the chosen version is gone. The bundled version has no replacement, so its failures are reported as usual.
- **Signals:** Whoever receives one may read and call everything, so all values are final before the first signal. Results from the cache are taken over in batches of a few milliseconds with one `progressChanged()` each, otherwise a long game that is opened again would take seconds.
- **Cache:** Results are stored in one file of at most 8 MB in the cache folder of the system, separately for each engine version, limit and number of variations. Searches for the board that ran out of time before they reached their depth are not stored. Damaged parts are dropped. In the browser, results only stay in memory.

| Level | Position of the game | Other position on the board | On phones and in the browser |
|---|---|---|---|
| Fast | 250,000 nodes | depth 12 or 0.3 s | depth 12 or 0.2 s |
| Normal | 2,000,000 nodes | depth 16 or 1 s | depth 16 or 0.6 s |
| Thorough | 6,000,000 nodes | depth 20 or 4 s | depth 20 or 2 s |

By default, the analysis uses half of the processor cores, at most four, on phones two and in the browser one. `expectedSeconds` says how long a game takes, judging by the speed of the last analysis on this device.

#### Why the results are reproducible

With one thread, Stockfish 19 counts its nodes itself and checks the limit after a fixed number of them. The clock has no influence without a time limit. `ucinewgame` empties the hash, all statistics of the search and this counter. The network only calculates with integers. The logarithm in its table of reductions and the conversion to centipawns use floating point, but are never close enough to the next integer for the processor to matter. Large memory pages, the number of cores and other processes do not change anything either.

`tst_stockfish` compares the program (AVX2 or whatever the processor offers), the library (SSE2) and WebAssembly with the same expected numbers, `tst_opera_game` all classes of a game. Different results remain possible only with another version of Stockfish. That includes the variant `lite` in the browser, which has another, smaller network. `full` has the same results as all other platforms.

More nodes make the classes better, but never exact: many moves lie close to a threshold, and moves of the same value change places. In eight historical games, 66, 73 and 77 % of the classes in the three levels agree with searches of 20 million nodes. Two such deep searches with different settings only agree in 78 % themselves. That is why the number of nodes must not depend on the device.

A further engine needs about 50 MB on desktop systems, where all processes share the network, and about 160 MB on Android, where they do not.

**Display:** `AnalysisPage.qml` decides what fits beside or below the board.

| Space in the panel | What is shown |
|---|---|
| At least 640 pixels high | Coach, graph, controls, and two tabs: moves with variations, overview |
| At least 520 pixels | Class of the move, graph, controls, and three tabs: coach, moves with variations, overview |
| At least 230 pixels | Class of the move, controls and four tabs: coach, moves, variations, overview with the graph |
| Less | Moves and controls. A button shows coach, variations and overview instead of the board until a move is chosen |

The pixels are multiplied by the text size. The evaluation bar stands beside the board. On narrow windows it lies above it if the board would become smaller otherwise.

- **Colors of the classes** are part of the SVG files, because the symbols look the same in every theme. `Theme.moveClasses` repeats them for the board, and `tst_themes` compares both. On the board, best, excellent and good moves share a lighter green, because their own color would hardly be visible on a green board. A dark frame helps on boards in a similar color.
- **Arrow for the best move:** `BestMove` decides what it means. After a move of the game that is rated good or worse, it shows the first choice of the engine in the position before, "Besser war …". After an excellent or best move, theory, a brilliant or great move, in open games and in lines of the user, it shows the best way to go on, "Am besten ist …". `core::hadBetterMove()` draws this line for the arrow, its text, the button "Besseren Zug zeigen" and the sentences of the coach. While the class of a move is still being calculated, there is no arrow, because its meaning is unknown. The first kind is white with a colored frame, the second one is filled with color. The text next to the board says which one it is, also where only moves and controls fit. If there is no space for the text either, the board leaves out the first kind. Arrows of the user have no frame. The arrow is shown by default, and the choice is stored.
- **Small board:** `MovePreview` holds the position after the move under the mouse, the keyboard focus or a resting finger, `PreviewBoard.qml` draws it. It opens after 300 ms, but at once if it is already open, and closes 150 ms after the mouse has left. It lies above the move, otherwise below it, otherwise beside it. A finger that rests keeps the list from scrolling and chooses among all moves in view, which `MovePreview` finds by their property `path`. A second finger ends that without playing anything. In a text, the nearest move counts for a finger. While the engine improves a line, its moves stay the same items and only the end grows or shrinks, so whoever is on a move stays there. Any change of the position, a new game and the lock close it.
- **Next key move:** `Commands.keyMove` leads to the next brilliant, great or weak move and begins again after the last one. With the setting "Nur eigene Fehler", only the weak moves of the side at the bottom of the board count, so turning the board changes the side. In a variation, the move of the game that it replaces counts as the current one, so after "Besseren Zug zeigen" it does not lead back to the same mistake. `MoveEvaluationModel::next()` searches what is already evaluated, so it works during the analysis as well. Without such a move, the button is disabled and `problem` says why: as a tooltip for the mouse, on the button itself for a finger. In a small panel, this button and "Besserer Zug" stay in view below the text of the coach, which scrolls. Open games, plain positions and the lock have neither button nor shortcut.
- **In the background** a phone pauses the analysis and continues it afterwards, see [Phones](#background-and-return).

### Coach

The coach explains in words why a move was good or bad. It works offline, with rules instead of a language model. `core/coach/` finds the reasons as data, `app/src/coach/` puts them into sentences.

```mermaid
flowchart LR
  evaluations[Evaluations of the game] --> explain["explainMove()"]
  explain --> mistake["findMistake()"]
  explain --> explanation[MoveExplanation: motifs, pieces, moves, numbers]
  mistake --> explanation
  explanation --> text["explanationText()"]
  explanation --> hints[squares and arrows]
  text --> comment[CoachComment]
  hints --> comment
  comment --> coach[Coach, for QML]
```

**A claim must be proven** by the position and the engine's line. Otherwise the coach says something simpler. `PlayedLine` holds what is needed for that: the last positions before the move, the move, and at most ten half-moves of the continuation.

- **Material at once** only counts in positions without an open exchange, and with the smallest gain after the first one. It is compared with the best of the last five positions, so taking back is not a gain. The text only names what is captured in the line and in an exchange that is still running.
- **Material later on** counts if one side still has it at the end of the line, with at least one more reply in between. It must happen within four moves, and the score has to agree: whoever stands 2.5 pawns worse than the pieces are worth has paid for them.
- **Threats** are found by letting the same side move twice.
- **Standing** divides the score into lost, worse, equal, better and won. The limits are 0.7 and 3 pawns.
- **Mates** are only mentioned up to four moves. A longer one means "won", because nobody can follow it, and the visible reason goes first.

| Motif | Mentioned only if |
|---|---|
| Fork, double attack | The piece attacks two targets that are worth more than itself or not protected, takes one of them within its next two moves, and the material stays won |
| Discovered attack, skewer | The piece behind takes its target in the line, and the material stays won |
| Removed or overloaded defender | The second piece was safe before, falls with the next move, and the material stays won |
| Loose piece | Nobody can take back, and the line keeps the gain |
| Pin | King, or a piece worth more than the pinned one and the attacker, on the same line. The attacker is safe, cannot be taken by the pinned piece, and the pinned piece does not simply leave |
| Sacrifice | Same rule as for brilliant moves, and the player is not worse afterwards. Not for a piece that hangs while the player answers a check |
| Offered pawn | The pawn can be taken for nothing, and the best reply does so |
| Only good move | Class great, with the score of the second-best move |
| Weakened king | The reply is a check that was impossible before the pawn move |
| Lost castling | The right is gone for good, and the opponent still has a queen |
| Lost time | A developed piece moves again without need, two others wait at home, and the best move would have developed one or castled |
| Escaped attack | The piece was really in danger, is safe now, and could not simply have taken its attacker |
| Aim at the king, knight in the center | The piece is not taken within the next three moves |
| Passed pawn | No pawn can stop it, and the opponent does not take it in the next three moves |
| Escape square | A rook or queen of the opponent could give check on the first rank at once |
| Prepared move or advance | The move was impossible before, or needs the protection. The engine plays it within its next three moves |

The remaining motifs are facts of the position, for example castling, development, an open file, or a threatened mate in one. The enum `Motif` lists all of them, the most important first.

**Good moves** get at most two reasons, the only good move three. Two motifs about the same topic do not go together. If a move says little by itself, `findNextStep()` adds how it goes on and what for: the player's next move after the best reply, or the reply itself if the player is lost.

**Weak moves** answer three questions: what does the move do, what did the player overlook, what was better? `findMistake()` looks for the cause in this order and stops at the first one:

1. The best reply mates soon or wins material at once.
2. The opponent wins material later in the line, or hunts the king with at least three checks. Checks that only trade pieces do not count.
3. The reply is strong without winning anything yet, for example a threat, a pin or a sacrifice.
4. Something arises in the line that does not arise after the best move: a threat of mate, an attack on a piece, a passed pawn, a lost endgame with only kings and pawns, a king that comes in, more developed pieces, pieces that have to run, a lost right to castle. `consequencesOf()` finds these for one line, and only the difference between the two lines counts.
5. Smaller damage, and at last what the best reply does.

If only one or two pawns fall in the middlegame but much more is lost, the pawns are not named as the cause. If nothing can be proven, the text says how the standing changed and names the best reply. The reason for the better move is found the same way from the player's point of view. If it only stops the punishment, the text says so. Damage that the best move would not have avoided either is not blamed on the move. A move of a better class that allows or misses a quick mate is explained in the same way, but the last sentence is "Mit … war sofort Matt möglich." or similar, never "Besser war …".

**Texts:** At most three sentences. Every sentence is a complete template in `tr()`, with a hint for translators about every placeholder if there are several. Pieces are inserted as complete phrases, for example „den Springer auf %1“, and the template only chooses the role: subject, object or recipient. A translation therefore never deals with German articles or cases. English gives all roles the same text, "the knight on %1", and every template may put its parts in another order. `asSentence()` adds the capital letter at the end. Where a whole sentence follows a colon, both parts are sentences of their own. The number of the move chooses between equivalent sentences, so the same move always gets the same text, and a series of quiet moves varies. `Coach` writes its texts again when the language changes. Names of openings are English, as in the list they come from.

**Moves in the text:** Every move in a text carries an invisible mark with its position while the text is made. `MoveLinks` removes the marks and looks the moves up in the engine's lines and in the game. What it finds can be previewed and played. A mere threat stays a word, because nobody could play it.

**Display:** The height of the coach does not depend on the text, longer ones scroll, so the controls below stay in place. Squares and arrows of the comment are only on the board while its text is in view. The app shows at most two arrows by itself: the best move first, then the answer of the opponent or what the piece attacks. The coach's own arrow for the better move is left out, because `BestMove` already draws it.

**Fairness:** `reviewMove()` in `core/` returns nothing for open games and plain positions, and so do `explainMove()` and `summarize()`. `Coach` checks the end of the game and the lock again whenever somebody reads it. Moves that the user tried out are not explained. `BestMove` and `MovePreview` have nothing to show during the lock either, not even for lines that were added to the game before.

**Limit:** The texts are as good as the search. Quiet moves in closed positions often have a plan that reaches further than the line. Then the coach names the next move, not the idea behind it. If a deeper search changes the score, statements such as "White is winning" can change as well.

### Engine

The app only knows the interface `Engine`. Positions are passed as FEN plus moves in UCI notation, so `engine/` does not depend on the chess logic. All calls return immediately, results arrive as signals.

| Folder | Platform | Stockfish runs as |
|---|---|---|
| `engine/uci/` | Linux, Windows, macOS, Android | official program in its own process, controlled through UCI |
| `engine/embedded/` | iOS, which does not allow other processes | library built from the official source code, in its own threads |
| `engine/web/` | Browser | npm package `stockfish` in a web worker, also controlled through UCI |

- **Scores** are always from White's point of view.
- **Searches** have a number. A new search replaces the running one, nothing more arrives for the old one.
- **Limits** are depth, time or nodes. Before a search with a number of nodes, the engine forgets everything from earlier ones.
- **Positions** are checked for their form before the engine gets them. Stockfish exits on an impossible position. The process then restarts, and the search fails with `InvalidPosition`.
- **Variants:** `engineVariants()` lists what the user can choose, `createEngine(id)` creates it. The browser has `lite` (default) and `full`, which is stronger and only downloaded when it is chosen. On the desktop, the versions that the user has added follow the bundled one. Android and iOS have exactly one.

| Platform | Location of Stockfish in the package |
|---|---|
| Linux, Windows | `libexec/owlmate/` |
| macOS | `Contents/Resources/stockfish`, because signing it again would break the Intel half |
| Android | `lib/arm64-v8a/libstockfish.so`, extracted during installation |
| iOS | Part of the app, the network is a file in the bundle |
| Browser | `stockfish/lite/` and `stockfish/full/` |

The official Android program is aligned to 4 KB memory pages, all other libraries in the package to 16 KB. Devices with 16 KB pages are expected to refuse it. `fitsMemoryPages()` recognizes that, the error is `NotForThisDevice`, and `GameAnalysis::possible` is false from then on: the app says so once per game, does not try again and does not offer it. Everything else works.

#### Versions of Stockfish

The desktop app finds newer versions of Stockfish and installs them. Phones only start programs that are part of the app, and in the browser a version consists of other files, so `ENGINE_UPDATES` leaves all of this out there, including the user interface.

| Part | Responsible for |
|---|---|
| `engine/uci/installed_engines.*` | Folder of the added versions: `<data of the app>/stockfish/<version>/` with program and license text |
| `engine/update/` | Library `OwlMateEngineUpdate`: list of releases, download, checksum, unpacking, trial |
| `app/src/stockfish/` | `StockfishVersions`: when to look, what to offer, all texts |
| `app/qml/stockfish/` | Page with the versions, questions before a download and a removal |

**Looking for versions:** The app reads the list of releases from the GitHub API. Drafts, previews and development builds do not count. This happens when the user asks for it, or at most once a day if the user has agreed to that. Without an answer to that question, the app never contacts GitHub on its own. A search that nobody has asked for is not shown and does not report failures. Whatever the user does in the meantime takes its place.

**Installing** a version goes through these steps. The version only gets its final name at the end, so an interruption never leaves an incomplete one behind.

```mermaid
flowchart LR
  ask[question] --> download --> checksum[SHA-256] --> unpack --> trial --> rename[final name] --> choose[chosen for the analysis]
```

- **Servers:** Only https, and only `api.github.com`, `github.com` and the two servers for its files, also after redirects. Addresses are built from the version, no address from an answer is used. The User-Agent contains only name and version of the app.
- **Checksum:** The one that GitHub states for the file in the field `digest`. Without it, nothing is downloaded. The archive is not opened before the comparison.
- **Archive:** An archive with links, devices or paths that lead outside is refused as a whole. Only two files are ever written, the program and the license text, and the app decides about their paths. Everything has a limit for its size. [miniz](https://github.com/richgel999/miniz) decompresses, no other program is started.
- **Trial:** The program has to report the expected name and version and to find a move. Otherwise it is deleted.
- **Interruptions:** An incomplete download stays and is continued, the checksum applies to the whole file. Another file, for example of a newer version, replaces it.
- **Never in the way:** Checksum and unpacking run in a thread of their own. Cancelling and the lock do not wait for it, even if the disk does not answer: the thread notices soon and deletes what it has written. Only quitting the app gives it a second. Both files are on the disk before the version gets its final name.
- **Links:** Whoever puts a link into the folder of the versions, for example to another disk, only loses the link when something is deleted, never what it leads to.
- **Several windows:** A lock file lets only one window at a time change the versions. The others see the changes once they open the page.
- **Removing** is possible for every added version that is not chosen. If the results on the screen come from it, they stay, but an unfinished analysis begins again.
- **Lock:** During a game against a friend, `StockfishVersions` ends everything at once, including a trial, and does nothing until the lock is removed. `AnalysisSettings` keeps the chosen version.
- **Protection of the system:** The app neither sets nor removes the quarantine attribute of macOS and does not sign anything. If Gatekeeper, a virus scanner or a missing right to execute files prevents the start, the trial fails, and the previous version stays.
- **What this does not protect against:** Checksum and file both come from GitHub. The comparison finds damaged and incomplete downloads and changes on the way, but whoever controls the account of the Stockfish project or GitHub itself can change both. There is no signature that the app could check. The trial starts the program with the rights of the user, so it is no protection against malicious code either. Other programs of the same user can change the installed versions at any time, as they can change the app itself. If a program starts others during the trial, only the program itself is ended. Stockfish does not do that.
- **Rights:** For every version there are links to its source code and to its license text. The text of an added version comes from its archive and is available offline.

### Sources of games

`GameSource` is the only way games get into the app. `open()` takes whatever somebody types or pastes and recognizes a Chess.com username, a link to a game, PGN or FEN. Results arrive as signals, errors as `SourceError` with a code.

| Folder | Contents |
|---|---|
| `sources/input/` | Recognizes the input, reads PGN and FEN |
| `sources/chesscom/` | Requests to Chess.com, cache, parsing, search for a linked game |
| `sources/search/` | `GameSearch`, the list of all games of a player, and its filter |

**Player search:** Chess.com offers one archive per month. `GameSearch` is a list model that starts with the newest month and loads older ones when the view reaches the end.

- One step loads months until 50 more games match, but at most 12 months. Then the state is `Paused`, and only `loadMore()` continues.
- Dates in the filter decide which months are loaded at all. Chess.com sorts games into months by Pacific time, so one day is added on both sides.
- A changed filter shows what is already loaded at once. If a month is on its way, the search waits for it instead of asking again, so trying out filters causes no additional requests.
- Rows are only added at the end. Months that are already loaded are reused after the filter changes.
- Variants such as Chess960 are listed but cannot be opened.
- The list only keeps what it shows. To open a game, `GameSource` reads its month again, usually from the cache.

**Linked game:** The public API cannot be asked for a single game.

1. An unofficial request to `www.chess.com/callback/` names players and end of the game. The game is then in the archive of that month.
2. If this request is not available, the state is `WaitingForUsername`. If the link contains a name, it is tried first. With the name of a player, a bisection over the months finds a live game, because their numbers increase with time. That does not apply to daily games, which can take months, or to links with a UUID, so these are only searched in the newest 24 months.

**Requests** to Chess.com are strictly sequential:

- Only `https://api.chess.com` and `https://www.chess.com` are allowed, also for redirects.
- Answers are limited to 64 MiB. Everything in them is checked before use.
- The User-Agent contains only name and version of the app. Cookies are neither stored nor sent.
- After status 429 the client waits as long as the server asks for, but at most two minutes. Failures of the server are retried twice.
- Answers are cached on disk, at most 100 MB, and confirmed with their ETag. Months that ended more than three days ago are used for 30 days without asking.
- If the server cannot be reached, cached answers are used and marked as offline.

**Running games** must not be analyzed. The archives only contain games that have ended. A linked game that is still running is refused, and so is PGN from Chess.com without a certain result. A bare position does not reveal where it comes from.

**Browser:** Qt sends requests with `XMLHttpRequest`. The API allows this for every website, but only without additional headers, so the browser sends its own User-Agent and uses its own cache. `Retry-After` is not visible there, the client then waits ten seconds. The unofficial request is not allowed, so links always need a username.

### Rooms

`room/` is the library `OwlMateRoom` in the namespace `room`: a game against a friend, without network and user interface. The connections are in [`connections/`](#connections), and the app uses both for [playing against a friend](#playing-against-a-friend).

One `RoomHost` holds the only valid state of a room. Both players are a `Participant`, also the one in the same app as the host. The host treats both alike, so it can move into a server without a change.

```mermaid
flowchart LR
  subgraph creator[app of the creator]
    p1[Participant] <-- Connection --> host[RoomHost]
  end
  subgraph guest[app of the guest]
    p2[Participant]
  end
  host <-- Connection --> p2
```

| Folder | Responsible for | Knows |
|---|---|---|
| `room/connection/` | Interface `Connection`: send, `opened`, `received`, `lost` | nothing else |
| `room/time/` | Interface `TimeSource`, replaced by the tests | nothing else |
| `room/access/` | Secrets and nicknames | nothing else |
| `room/rules/` | `LiveGame` with clock, offers and all ends of a game | `core/`, `time/` |
| `room/protocol/` | Messages, their JSON format, common time limits | `rules/`, `access/` |
| `room/fairplay/` | Fair play checks | `protocol/`, `rules/`, `access/` |
| `room/presentation/` | Presentation of a finished game: views, evaluations, the presented game, who leads | `core/` |
| `room/host/`, `room/participant/` | The two sides, which put everything together | all of the above |

How two apps find each other and what an invitation looks like is not part of `room/`, see [Connections](#connections). An invitation only has to contain the secret from `createSecret()`.

**Protocol:** Every message is a JSON object with the field `type`. Reading is strict: a message that is too long, incomplete, unknown or out of range is invalid, and so is one at the wrong time. Then the host refuses the connection, or the participant leaves the room. The first message is the greeting of the host with its version, the time control, and whether there are checks. If the version differs, the participant says which of the two apps is too old, and does not send the secret. Every change of a message needs a new `kProtocolVersion`.

**Joining:** A participant shows the greeting and waits for `join()`. The host compares the secret in constant time. After ten wrong ones nobody can join any more, except for players who already have a seat. A third player is refused. So is a player who joins again while the host has not noticed yet that the old connection is gone, which takes up to 15 seconds. If the connection breaks at the very moment of joining, before the token has arrived, the seat of the second player is only free again once the game has ended by absence. The first game begins when both seats are taken, every further one when both want a rematch, with changed colors. Whoever joins after a game sees nothing of it, because it belongs to those who played it. Only somebody who comes back with a token still learns how it ended.

**Rules of the game**

- The clocks start with the first move of White, which is free and gets no increment. A move that arrives at zero is too late. Out of time is a draw if the opponent has too little material to checkmate. The time that a message needs counts as time to think.
- Resigning, leaving or staying away before both have made a move ends the game as `Aborted`, without a loser and without a result. Running out of time counts as always.
- An offer of a draw is declined by the next move of the opponent. A move of the player who offers does not take it back. Two offers at the same time are an agreement.
- Threefold repetition and 50 moves need a claim by the player to move.
- Moves show at once and are taken back if the host refuses them. After a lost connection an unconfirmed move is sent again.
- The participant checks every news of the host with `core/`. If a move is illegal, was never made by its own player, or contradicts what was known, or if the end does not fit the board, it leaves with `ImpossibleGame`. It cannot check the clock of the host, or a claim that somebody has resigned or agreed to a draw.

**Interruptions**

| Situation | What happens |
|---|---|
| Nothing heard for 15 seconds, or connection lost | The player counts as away. The clock goes on, because otherwise pulling the plug would be free time to think |
| Nothing heard for 60 seconds | The connection is given up and a new one is made |
| Back within 5 minutes | Same seat by a token, complete state. A connection that is older than the last one of the player cannot take the seat |
| Away for 5 minutes | The game is lost, as with time. If both are away, it ends without a result |
| Host cannot be reached for 5:15 minutes | The participant gives up its seat for good. The game stays without a result, because nobody knows it |
| The device of a participant was asleep | It tries to come back at once, not after the usual pause. There are at least 30 seconds for that, even if the time was over |
| The device of the host was asleep | The time of the game stood still, because nobody could move. A player who does not come back afterwards does not lose, the game ends without a result. After 5 minutes of sleep it does so at once, because the other player has given up by then |

Sleep means that nothing runs: phones stop an app in the background, and computers can be closed. The time goes on nevertheless (`SystemTime`), and an alarm that comes late tells that there was a sleep. Timers of the system stand still as well, so the app calls `TimeSource::wakeUp()` once it is in front again. If the sleep was longer than the 60 seconds after which every connection is given up, the host drops all connections by itself: the others are gone by then, but nothing says so.

The limit of 5 minutes is long enough for a restart of a router or an app, or for a new exchange of invitation texts, and also ends games without a clock.

**One window for a seat:** The token is all that leads back to a seat, and `room/` cannot see other windows. If two windows hold the same token, and one of them leaves while it is not connected, it unlocks, although the other one can still play. So the app has to make sure that only one window at a time has a `Participant` with a token, for example with a lock file next to the stored `access()`, and that it takes the token only from there.

**Lock:** `Participant::isPlaying()` is the only thing that decides whether engine, evaluation, coach and other games are locked. It ends when the host reports the end, or when the participant gives up its seat. That is safe because the token is deleted at the same time: whoever may analyze cannot make a move in that game any more (with one window for a seat, see above), and the host counts the player as away. So a player whose opponent or host has disappeared can wait or leave at once with `leave()`. After a restart of the app, the lock is on from the first moment, because the app stores `access()` during a game. Only the host can end it earlier. Starting the app again and again only makes it longer. If a second window takes over the seat with the stored `access()`, the first one stays locked, because the game goes on. The room itself ends with the app of its host.

#### Presentation

`room/presentation/` lets one player show a finished game to the other. It has no network and no user interface either.

- **When:** After the end of a game in the room, or in a presentation room. Such a room has `RoomTerms::presentedGame` and no game, clock or lock. During a game the host refuses every message of a presentation, so it can never lift the lock.
- **Presented game:** Players, event and date are cleaned of invisible characters and of U+FFFD. The host sends the game right after `Joined` to every seat, as PGN of the main line with all headers and the result, without comments and variations, at most 256 KiB. The participant reads it with `core/` and refuses it if it is damaged, has illegal moves, no result or is too long. The guest sees players, result and date before joining.
- **Roles:** `startPresentation` makes the sender the leader and the source of the game analysis. `takeControl` and `handOver` carry the epoch of the leadership that the sender knows. The host takes the first request with the current epoch and counts it up. A second request with the old epoch is ignored, so two requests at the same moment end with one leader on both sides.
- **View:** The leader sends `view`: the ply of the main line, a line of at most 256 moves from there, and at most 64 marks. The host passes it on only from the current leader, the follower checks that every move is legal. Turning the board is not shared.
- **Analysis:** `evaluations` carries at most 16 positions with at most 5 lines of 32 moves each. Evaluations of the game come only from the source, those of the board only from the leader. Host and follower check the limits and every move. The follower shows them instead of its own engine.
- **Background:** The leader's app sends `paused` while it is in the background. The other sees a note, the analysis waits.
- **Interruptions:** A follower whose connection is lost may look around freely and follows again when it is back. The leader then sends its view and the source its evaluations again. If a player leaves the room or its seat is given up, or stays away longer than the limit for absence, the presentation ends for the other, which keeps its analysis. A request to take over or hand over that has no answer before a new `Joined` is forgotten.
- **Newcomers:** In a room for games, a new seat that has not played the last game stops the presentation, so it never receives views of that game. `PlayerState::hasPlayed` tells both participants about it, so `Participant::mayPresent()` knows beforehand that the host would refuse.
- **Dishonest host:** A participant refuses `state.game` in a presentation room. A new game in the room ends the followed presentation locally, and views or evaluations without a presented game are ignored.
- **Types:** `PresentationState` lives in `presentation/presentation_state.h`, so `room/presentation/` depends only on `core/` and not on the protocol.
- **End:** `endPresentation` from either side, a rematch or leaving the room ends it. Both keep what they have.

The protocol has version 2 since then. Messages may be up to 96 KiB long, so the link splits them into pieces.

#### Fair play checks

`FairPlayReferee` belongs to the host and asks both apps the same questions, also the one of the creator, at the start of a game, every 20 seconds, and after an interruption. `FairPlayWitness` answers for the participant. They use the connection of the game. `LiveGame` does not know about them, so they can be changed or removed without touching the rules.

| Part of the answer | Hint if |
|---|---|
| Random value of the question | It belongs to no open question, for example because an older answer was used again |
| Checksum of this value, the version of the protocol, the starting position and all moves | It differs from the game of the host |
| Clocks | They differ by more than two seconds and the time that question and answer took |
| Lock | Engine or analysis are not locked |
| Background | The app was not in front during the game: how often and how long |

- **Nothing ends a game.** Hints are only counted. After the end, both sides receive the same `FairPlayReport` with numbers. It accuses nobody, and the user interface must not do so either.
- **Slow connections** are not suspicious. An answer after more than 30 seconds only counts as late. An answer is missing if it does not come although the player can be heard. Questions during an interruption do not count.
- **Before joining**, the greeting says whether there are checks. This cannot change later in the room. The host switches them off with `RoomTerms::fairPlayChecks`. Then no question is asked or answered.
- **Privacy:** `AppStatus` is everything that the checks learn about the app: the lock and the time in the background. Nothing about other programs, windows, files or the device is read or sent.
- **Limits:** The source code is open, and every app runs on the device of its player. A changed app can answer whatever it wants, and a changed host can write any report. A second device, another program in front of the app's window on a large screen, or a second copy of the app is not noticed. The checks find accidents and make cheating less convenient, no more. What happens between the last question and the end of the game is not part of the report.

#### Another connection or a server

`Connection` promises only one thing: messages arrive complete and in order. [`connections/`](#connections) has the direct connection with WebRTC. To use another way, for example a WebSocket or TCP:

1. Derive a class from `Connection`. Emit `opened()`, `received()` and `lost()`, never from within `send()`. Report `lost()` if an attempt fails or the connection is gone for good. Short interruptions that the implementation repairs itself need no signal.
2. The object is deleted with `deleteLater()`, so it lives until control returns to the event loop, even if the user interface deletes a `Participant` or a `RoomHost` within one of its signals.
3. Encrypt it, and make sure that it leads to the host of the invitation, for example with the fingerprint of its certificate. The secret and the tokens are sent through it.
4. Give every incoming connection to `RoomHost::add()`, and a function that makes a new connection to `Participant`. The participant calls it again after a loss. It may take any time, for example until the user has passed on another text. The player in the app of the host needs a connection as well, `dialWithinApp()` makes a simple one within the process.

If a new connection needs an exchange of texts between the players, that has to happen within the 5 minutes. A connection that recovers by itself after a change of the network is therefore better.

Only the code of the app that creates `HostPairing` and `GuestPairing` then has to change. `room/` and the user interface of the game stay the same, and `connections/` can be deleted except for `local/`.

For a server, create the `RoomHost` there with the `RoomTerms` and the secret from the creator, and call `add()` for every connection. It needs `room/`, `core/` and Qt Core, and an event loop. Short codes, the end of unused rooms and a limit on requests per address are tasks of the server around it. The app then only needs a `Connection` to the server for both players.

### Connections

`connections/` is the library `OwlMateConnections` in the namespace `connections`. It connects two apps directly, without a server in between. Three things are separate, so that each can be replaced without the others:

```mermaid
flowchart LR
  room[RoomHost, Participant] -- room::Connection --> pairing[HostPairing, GuestPairing]
  pairing -- HostExchange, GuestExchange --> exchange[how the data get to the other app: texts, later a server]
  pairing -- Link --> link[how the apps are connected: WebRTC]
  exchange --> data[Offer, Answer]
  pairing --> data
```

| Folder | Responsible for | Knows |
|---|---|---|
| `connections/data/` | `Offer` and `Answer`: what both apps have to know about each other, as bytes. Strict when reading | nothing else |
| `connections/exchange/` | Interfaces `HostExchange` and `GuestExchange`: bring these data to the other app | `data/` |
| `connections/exchange/text/` | First implementation: the players pass on two texts | `data/` |
| `connections/pairing/` | `HostPairing`, `GuestPairing`: connect once and again after every loss. Interface `Link` | `data/`, the interfaces |
| `connections/webrtc/` | `Link` with libdatachannel (`native/`) or with the WebRTC of the browser (`web/`) | `data/`, `Link` |
| `connections/local/` | Connection within the app, for the player who is the host | nothing else |

**Steps:** The host describes itself: a random password for the search, the fingerprint of its certificate, and its addresses. This and the secret of the room are the offer. The guest creates its own description from it, the answer. As soon as the host has the answer, both look for a way to each other. One offer is for one guest. The limits are in `PairingLimits`: 15 minutes for the exchange and 60 seconds for the search. Then everything stops, including the requests to the STUN server.

**Encryption:** The data channel uses DTLS. Both sides only accept the certificate whose fingerprint is in the offer or answer. So the connection is as safe as the way of these data: whoever can read and change them, for example the operator of a messenger, could step in between.

**Messages** are split into chunks of 64 KiB, because Chrome does not receive more than 256 KiB at once. The limits for whole messages are those of the protocol. Whoever sends much faster than the other side reads loses the connection after 4 MiB.

#### After a loss

- An interruption of up to about 25 seconds is bridged. The messages arrive afterwards.
- After that, the connection is lost, and `Participant` calls `dial()` again. Two things then happen at the same time. Both apps try the data that they already have, because certificate, password and port stay the same during a pairing. And the host hands a new offer to the exchange, in case that its address has changed. Both wait for at most 15 minutes, longer than any game can.
- **After sleep,** `wakeUp()` begins the search again, because iOS may have closed the sockets without a word. Two minutes in the background on either side then cost about a second, without a new exchange (`tst_sleep` with `SLEEP_SECONDS=120`). If the own description is not ready yet, the preparation begins anew, with its full time.
- **The room gives up a connection** with `discard()` after 60 seconds of silence. The pairing notices that by the destroyed object and makes a new one.
- **One room only:** After the first invitation, a `GuestPairing` ignores those of other rooms, and `TextProblem::OtherRoom` says so. Otherwise a guest who pastes the wrong text during an interruption would lose the seat and send its token to a stranger. For another room, the app creates a new pairing. After a restart, it passes the secret of the stored `Access` to `start()`.

| Situation, measured with simulated routers | What happens |
|---|---|
| No network for 20 seconds | Bridged |
| No network for 50 seconds, same address afterwards | Lost, then back without a new exchange |
| One side changes its network, the other one can be reached from outside | Goes on after about 6 seconds with the known data, half a minute later interrupted once more for a second |
| One side changes its network, the other one is behind a normal router | Lost. Needs a new exchange, or the way back to the old network. Routers only let in packets from addresses that have been contacted before |
| The app of one side was closed | Needs a new exchange, because the certificate is gone |
| Browser | Every loss needs a new exchange, because a web page cannot choose its password and port |

With texts, a new exchange means that the players have to pass on two of them again. An exchange that needs nobody makes all of these cases invisible.

#### Another exchange

An implementation for a server that keeps the data for a moment derives from `HostExchange` and `GuestExchange`:

1. Transport the bytes of `writeOffer()` and `writeAnswer()`, and read them with `readOffer()` and `readAnswer()`, which check everything. Keep them secret and unchanged on the way, for example encrypted with a key that the server does not know. `Offer::secret` opens the room.
2. `publish()` replaces the offer before, ends with `answered()` or `failed()`, and respects the limit. Only pass on an answer whose `offer` is the `offerId()` of the last offer, and only one per offer.
3. `fetch()` only accepts offers with the given secret, once there is one. It also waits for an offer that comes later: after a loss, the guest often asks before the host has noticed anything. An offer that was already used does not count again.
4. `cancel()` stops everything. No signal comes from within a function, or after `cancel()`.
5. Everything can happen again at any time during a game. Remember what is needed for that, such as a code.
6. A new reason for a failure needs a value in `PairingProblem`.

`tests/connections/direct_exchange.h` is the smallest example.

#### Texts

`TextHostExchange` and `TextGuestExchange` work without any server. A text is the word `ChessRoom`, its length, and letters and digits (Base62) with the end of its validity, the data and a checksum. Line breaks, spaces, quotation marks and words around it do not matter. With one address in the local network, one of the router and one with IPv6, an invitation has 179 characters and an answer 165. `TextProblem` names what is wrong. Only the host decides whether an invitation has expired, by its own clock. The guest merely gets a hint, `invitationSeemsExpired()`, because its clock may be wrong. The word, the length and the checksum have to stay the same in every version, so that an old app can say that it is too old.

#### Addresses and privacy

- **In the offer and answer:** at most two IPv4 addresses and one IPv6 address of the device, and the public address of the router. Without the local ones, two devices in the same network would often not find each other. Both players and whoever transports the data can see them. Browsers replace the local addresses with random names.
- **During the game,** each app knows the address of the other one, as with every direct connection.
- **The STUN server** tells an app its public address. It sees this address and the time, but neither the room nor the other player. `WebRtcSettings` sets the server, an empty name switches it off. Then only connections within a network, or with IPv6 that no firewall blocks, are possible.

| Public STUN server | Operator | Conditions and privacy, as of 2026-12-24 |
|---|---|---|
| `stun.cloudflare.com:3478` (default) | Cloudflare, USA | [Documented as free and unlimited](https://developers.cloudflare.com/realtime/turn/faq/). Privacy policy without a statement about STUN |
| `stun.l.google.com:19302` | Google, USA | Widely used, but no documented conditions |
| `stun.nextcloud.com:443` | Nextcloud, Germany | Meant for Nextcloud Talk, no conditions for other apps |

An own STUN server is a small program without data, for example coturn.

**No direct way:** Some routers use another port for every address, above all in mobile networks and companies. If both sides have one of these, or a firewall blocks UDP, there is no direct way, and `PairingProblem::NoDirectWay` says so. Only a TURN server that passes on everything could help. The data already have a kind for its addresses, and libdatachannel supports it. It would need a setting for server and password.

#### libdatachannel

`cmake/WebRtc.cmake` builds libdatachannel with libjuice, usrsctp and Mbed TLS from the unchanged source code, as static libraries, without media and WebSockets. Everything about it stays in `connections/webrtc/native/`.

- **Threads:** The library calls back from its own threads. `Inbox` is the only place that they reach, and it brings everything to the thread of the link in the same order.
- **Attempts:** libdatachannel gives up the search after 40 seconds. `NativeLink` therefore starts one attempt after another, so that players have minutes for their texts. It also ends an attempt whose handshake takes more than 10 seconds. Otherwise a side that has disappeared in the middle of it could not come back for a minute.
- **Mbed TLS** encrypts on all systems, also where Qt brings OpenSSL. That way, the tests on Linux check the same code that runs everywhere, and nothing has to be installed for the build. It adds about 0.6 MB, all libraries together 2.7 MB.
- **Fingerprint:** With Mbed TLS, libdatachannel 0.25.0 lets a guest in that shows no certificate at all. `NativeLink::isRightPeer()` closes this gap. `tst_missing_certificate.cpp` checks it.
- **Settings of Mbed TLS:** `cmake/mbedtls/` switches off what no data channel needs, for example RSA, passwords shared in advance and TLS 1.3.

In the browser, `browser_link.js` uses `RTCPeerConnection`. It was tested in Chromium against the native link. `browser_link.cpp` has not been compiled with Emscripten yet.

### Encryption

This is about https. Direct connections use Mbed TLS, see [above](#libdatachannel).

Qt Network loads the library for https at runtime.

| Platform | Library |
|---|---|
| Linux | OpenSSL 3, copied into the AppImage from the build machine, because newer systems no longer have it |
| Android | OpenSSL, built from source by `cmake/AndroidOpenSsl.cmake`, because neither Qt nor Android provides it |
| Windows, macOS, iOS | Part of the system: Schannel, Secure Transport |
| Browser | Part of the browser |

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

The application ID is `io.github.pauldoenicke.owlmate`, on macOS `io.github.pauldoenicke.OwlMate`. There, Qt stores the settings under the reversed domain with the name of the application, and macOS stores its own under the bundle identifier. If both differed only in case, they would overwrite each other in one file. The ID must not change after the first release, because systems would treat the app as a different one.

Before the first release, the app was called SchachAnalyse and stored settings and data under that name. `OldNameTakeover` copies them at the first start, before anything reads a setting:

- **Only into empty places.** Nothing is overwritten. As soon as there is a setting, a game, a version of Stockfish or a set of pieces under the new name, nothing happens any more.
- **An abort loses nothing.** Every file gets its final name when it is complete, and the file `takeover-unfinished` exists until the end. With it, the next start adds what is missing. A lock file lets only one window do that. Another one waits for ten seconds and then starts without the old data. What it stores meanwhile stays.
- **The old app may be running.** It keeps everything and stays usable. Only the seat in an interrupted game moves, because nobody may hold it twice. If a window of the old app is playing, the seat stays there.
- **Addresses** of files in the settings lead to the copies.
- **After a failure,** for example because the disk is full, the app starts nevertheless, and the next start tries again. The file `takeover-unfinished` lists what has arrived, so that nothing comes back that the user has deleted since then. Every start counts as an attempt, also an aborted one. After three, the file stays, and nothing is taken over any more. The old folder still has everything. Caches are only tried along with the rest.
- **The lock of the analysis** does not reach from the old app to the new one: during a game in the old app, the new one does not know about it.

On Android the `versionCode` is calculated from the version: major × 1,000,000 + minor × 1,000 + patch + 1.

## Third-party components

New dependencies need a license that is compatible with GPL-3.0.

| Component | License | Used on |
|---|---|---|
| Qt | LGPL-3.0, Qt for WebAssembly GPL-3.0 | all platforms |
| [chess-library](https://github.com/Disservin/chess-library) 0.9.13 | MIT | all platforms |
| [chess-openings](https://github.com/lichess-org/chess-openings) of 2026-11-20 | CC0-1.0 | all platforms |
| [miniz](https://github.com/richgel999/miniz) 3.1.2 | MIT | Linux, Windows, macOS |
| [libdatachannel](https://github.com/paullouisageneau/libdatachannel) 0.25.0 with [libjuice](https://github.com/paullouisageneau/libjuice) 1.7.6 | MPL-2.0 | all platforms except the browser |
| [usrsctp](https://github.com/sctplab/usrsctp), commit 6a768c46 | BSD-3-Clause | all platforms except the browser |
| [plog](https://github.com/SergiusTheBest/plog), commit 94899e0b | MIT | all platforms except the browser |
| [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) 4.1.2 | Apache-2.0 or GPL-2.0-or-later | all platforms except the browser |
| Stockfish 19 with incbin | GPL-3.0-or-later, Unlicense | all platforms |
| Stockfish.js 19.0.2 | GPL-3.0 | browser |
| [OpenSSL](https://openssl-library.org) 3.5.10, on Linux 3.0.13 from Ubuntu 24.04 | Apache-2.0 | Android, Linux |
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
