# Code guide

## Application (`app/`)

| File | Purpose |
|---|---|
| `src/main.cpp` | Starts the application and exits with code 1 if the window cannot be created |
| `src/application.h`, `src/application.cpp` | `setApplicationInfo()` sets name, version and ID, `loadWindow()` loads the main window, `openArguments()` opens the file from the command line |
| `src/game/game_session.*` | `GameSession`: the game on the board, navigation, moves by the user, promotion |
| `src/game/move_list_model.*` | `MoveListModel`: moves, variations, comments and result as rows |
| `src/game/move_path.*` | `MovePath`: way from a position of the game along a line, to show or play it |
| `src/game/move_text.*` | Moves with German piece letters, comments without embedded commands |
| `src/game/game_file.h` | `GameFile`: the file of a game, its fingerprint and why it must not be replaced |
| `src/game/kept_game.h` | `KeptGame`: a game with everything that has to come back after a restart |
| `src/game/session_keeper.*` | `SessionKeeper`: stores the games, the place and the view on phones and brings them back at every start |
| `src/game/session_store.*` | `SessionStore`: the file for that, its checks, and the number of failed starts |
| `src/game/running_game.*` | `RunningGame`: lets all windows know that one of them plays against a friend |
| `src/friend/friend_game.*` | `FriendGame`: a game against a friend for the user interface, from the lobby to the end |
| `src/friend/friend_game_archive.*` | `FriendGameArchive`: writes finished games into files if the user wants that, and stores the answer |
| `src/friend/friend_game_lock.*` | `FriendGameLock`: locks the app during such a game in any window, and allows a room in one window only |
| `src/friend/room_way.h`, `src/friend/room_step.h` | Interface `RoomWay`: how a player gets into a room, and the steps to show. `RoomWays` makes them |
| `src/friend/direct/` | The only `RoomWay` so far: `DirectHost` and `DirectGuest` with texts and WebRTC, `directRooms()` puts them together, `StunSetting`, texts for all problems |
| `src/friend/direct/local_network.*` | Asks for the permission that Android needs for devices in the same network |
| `src/friend/stored_seat.*` | `SeatStore`: the way back into a running game, on disk during the game |
| `src/friend/foreground_watch.*` | `ForegroundWatch`: how often and how long the app was not in front |
| `src/friend/live_clock.*` | Running clock as the board shows it |
| `src/friend/room_text.*` | Everything that `room/` reports in words: problems, ends of a game, fair play checks, players and result of a presented game |
| `src/presentation/presentation.*` | `Presentation`: the presentation of a finished game for QML. Roles, status line, steering of the board, sharing of view and analysis, pause in the background |
| `src/presentation/shared_board.*` | Converts between a node of the game and the place of `room/` (ply of the main line plus line), and the marks of the board. Counts the moves that a view would add |
| `src/presentation/shared_analysis.*` | Converts results of the engine into `SharedEvaluation` and back, with limits and only legal moves |
| `src/game/player.*` | `Player`: name, rating, clock and captured pieces at one position |
| `src/analysis/game_analysis.*` | `GameAnalysis`: order of the searches, progress, lock, results for QML |
| `src/analysis/move_evaluation_model.*` | `MoveEvaluationModel`: score, class, loss and best move for each position of the game |
| `src/analysis/position_evaluation.*` | `PositionEvaluation`: score and variations of the position on the board as texts |
| `src/analysis/analyzer_pool.*` | `AnalyzerPool`: several positions at the same time, cache, lock. The only place that creates engines |
| `src/analysis/position_analyzer.*` | `PositionAnalyzer`: one engine with one search at a time, its start and restart |
| `src/analysis/move_preview.*` | `MovePreview`: position after one move of a line for the small board, opens and closes it |
| `src/analysis/analysis_cache.*` | `AnalysisCache`: results in memory and on disk |
| `src/analysis/analysis_level.*` | What each level searches: a number of nodes for the game, a time for the board, and how many engines fit |
| `src/analysis/analysis_settings.*` | `AnalysisSettings`: bar, number of variations, choice of the key moves, threads, memory, choice of Stockfish and the way back to the bundled one |
| `src/stockfish/stockfish_versions.*` | `StockfishVersions`: search, installation and removal of versions for the user interface, daily search, lock. Desktop only, like everything in this folder |
| `src/stockfish/update_error_text.*` | Explains every `UpdateError` and what the user can do |
| `src/analysis/engine_provider.h` | Where the engines come from and what they may use, replaced by the tests |
| `src/analysis/engine_result.*` | Converts between the types of `core/` and `engine/` |
| `src/analysis/engine_error_text.*` | Explains errors of the engine in German |
| `src/coach/coach.*` | `Coach`: comment on the move on the board and summary of the game for QML, silent when it has to be |
| `src/coach/best_move.*` | `BestMove`: the arrow for the best move, its meaning, the way to it and the setting for it |
| `src/coach/move_links.*` | `MoveLinks`: finds the moves in a text of the coach, so that they can be shown and played |
| `src/coach/coach_comment.h` | `CoachComment`: text, class, squares and arrows |
| `src/coach/explanation_text.*` | Puts the whole explanation of a move into at most three sentences |
| `src/coach/reason_text.*` | One sentence for every motif |
| `src/coach/noun_phrase.*` | Pieces, sides and material with article and case |
| `src/coach/move_name.*` | Moves with German piece letters outside of the game, and how a text writes them |
| `src/coach/board_hints.*` | Squares and arrows that belong to the text |
| `src/coach/summary_text.*` | Key moment and most frequent problem of each side |
| `src/board/board_model.*` | `BoardModel`: the 64 squares with piece, highlights and name for screen readers |
| `src/board/board_drawing.*` | `BoardDrawing`: marked squares and arrows with their outline |
| `src/board/piece_name.*` | File name and full name of a piece |
| `src/load/game_loader.*` | `GameLoader`: the one place for loading, from text, file, clipboard, link and results of the search |
| `src/load/file_content.*` | Reads a file safely, and its fingerprint |
| `src/load/save_obstacle.*` | Why saving must not replace a file |
| `src/load/pgn_file_name.*` | Name of a PGN file without characters that some system does not accept |
| `src/load/recent_games.*` | `RecentGames`: what was opened last, for the menu |
| `src/load/file_open_listener.*` | `FileOpenListener`: files that macOS and iOS hand to the running app. Deletes the copies of iOS |
| `src/load/incoming_games.*` | `IncomingGames`: decides about what other apps on Android hand over |
| `src/load/android_intents.*` | Connects it with the Java part in `packaging/android/src/`. Only built for Android |
| `src/load/received_file_name.*` | Name of a file as another app states it, without anything dangerous or invisible |
| `src/navigation/edge_swipe.*` | `EdgeSwipe`: the swipe from the left edge on the iPhone |
| `src/load/text_encoding.*` | Reads UTF-8, UTF-16 and Windows-1252 |
| `src/load/game_choice_model.*` | `GameChoiceModel`: the games of a file with more than one |
| `src/load/problem_text.*` | Explains the errors of the chess logic in German |
| `src/load/source_error_text.*` | Explains every `SourceError` and what the user can do |
| `src/load/game_saver.*` | `GameSaver`: PGN as file, download or in the clipboard |
| `src/pieces/piece_sets.*`, `src/pieces/piece_import.*` | Built-in and imported pieces, checks of the imported files |
| `src/pieces/svg_check.*`, `src/pieces/drawing_effort.*` | Reject drawings that load other files or take too long |
| `src/pieces/piece_image_provider.*` | Draws pieces for `image://pieces/<set>/<piece>` |
| `src/search/player_search.*` | `PlayerSearch`: state, messages and filter of the search for the user interface |
| `src/search/search_results.*` | `SearchResults`: the found games with texts for the list |
| `src/search/filter_draft.*` | `FilterDraft`: the filter while it is being changed, and its description |
| `src/search/game_text.*` | Outcome, time control, accuracy and dates in words |
| `src/search/recent_players.*` | The names searched last |
| `src/settings/activity_background.*` | Gives the background of the activity of Android the color of the window. Only built for Android |
| `src/settings/appearance.*` | `Appearance`: theme, mode, colors, pieces, text size |
| `src/settings/theme_catalog.*` | All themes. A new theme is one more entry |
| `src/settings/app_theme.*` | `AppTheme`, `ThemeSurfaces` and the colors calculated from them |
| `src/settings/tinted_image_provider.*` | Draws icons and motifs in a color: `image://tinted/<color>/<file in assets>` |
| `src/settings/contrast.*` | Contrast according to WCAG 2, readable text colors |
| `src/settings/old_name_takeover.*` | `OldNameTakeover`: copies settings and data that the app has stored under its former name. Only for early users, can be removed after a few releases together with its test and the call in `main.cpp` |
| `src/settings/window_placement.*` | Size, position and state of the window, also after a screen is gone |
| `src/menu/key_names.*` | Shortcuts as they are printed on a German keyboard, names of menus without the mark for Alt |
| `src/menu/mac_menu_names.*` | `MacMenuNames`: names in the menu of the app on macOS, by which Qt also recognizes our entries for it |
| `qml/Main.qml` | Main window with the layout for desktop, tablet and phone |
| `qml/theme/` | `Theme.qml` with colors, sizes and durations, `Backdrop.qml` for the background |
| `qml/board/` | Evaluation bar and board with input by mouse, touch and keyboard, pieces, arrows of the user and automatic ones, promotion, rows of the players |
| `qml/analysis/` | Move list, controls, tools for drawing, and everything the analysis shows apart from the bar. `MoveClasses.qml` has names and symbols of the classes, `ClassIcon.qml` is the only component that draws them |
| `qml/coach/` | What the coach says, the buttons for the better and the next key move, and the note about the arrow. `CoachText.qml` shows a text with its moves |
| `qml/preview/` | `PreviewButton.qml` is the base of every move with a small board, `PreviewBoard.qml` is that board |
| `qml/friend/` | Pages of a game against a friend. `FriendPage.qml` chooses the one for the current state, `ConnectPage.qml` shows the steps of the connection, `PlayPage.qml` lies next to the board during the game |
| `qml/load/` | Loading and saving, choice of a game, questions about unsaved moves and the player of a linked game, file dialogs, drag and drop |
| `qml/search/` | Games of a player on Chess.com, progress and messages. `QuickFilters.qml` lies above the list, `FilterSheet.qml` has all filters |
| `qml/settings/` | Pages for the appearance and for the analysis |
| `qml/stockfish/` | Versions of Stockfish: search, installation, choice, removal. Other files load the page by its address, because only the desktop app contains it |
| `qml/menu/`, `qml/navigation/` | Commands, menu bar, switching between the views |
| `qml/controls/` | Shared buttons, texts and pages |

Loading a game from another source:

```cpp
auto *session = engine.singletonInstance<GameSession *>("OwlMate", "GameSession");
session->setGame(game, file); // core::Game, shows its start, asks first if unsaved moves would be lost. GameFile only for local files
```

`GameLoader::loadText(text)` takes everything that `GameSource` understands. It also reports problems, asks for a missing username and offers the choice between several games. Games arrive after the call has returned. The window reacts to these signals:

| Signal | Reaction |
|---|---|
| `GameLoader::inputNeeded()` | Shows the view for loading with an error, a choice or a question |
| `GameLoader::searchStarted()` | Shows the results of the search |
| `GameSession::gameChanged()` | Shows the board |
| `GameLoader::gameShown(side)` | Turns the board to the side of the player whose game was opened |
| `GameLoader::refused(reason)` | Shows why nothing is loaded during a game against a friend |

A file without an address on this device, for example from another app on a phone, comes with its name and content:

```cpp
const int number = loader->awaitFile(); // 0 if nothing can be loaded now. Shows that the file is being read
loader->finishFile(number, name, content); // later. Ignored if the user has stopped it or loaded something else
loader->loadContent(name, content); // the same without a pause
```

A new command needs a property in `Commands.qml` with text and `keys`, and an entry in `AppMenuBar.qml`. Set `available` if only some platforms have it:

```qml
readonly property Command saveAs: Command {
    text: qsTr("Speichern unter …")
    keys: StandardKey.SaveAs // or text such as "Ctrl+L" or "A"
    listening: !root.blocked // root.listening for keys without Ctrl
    available: root.desktop
    enabled: available
    onTriggered: root.saveAsRequested()
}
```

`loadWindow(engine, sources, engines, rooms, isPhone)` accepts other servers for Chess.com, another engine and another way to connect with a friend, and behaves like on a phone if asked to. The tests use that to talk to a local server and to `tests/engine/test_engine.cpp`.

Game against a friend in QML:

```qml
AppButton { text: qsTr("Raum erstellen"); onClicked: FriendGame.createRoom(300, 3, FriendGame.White, true) } // 5 min + 3 s
AppText { text: FriendGame.outgoing } // to pass on, FriendGame.enter(text) takes what comes back
AppButton { visible: FriendGame.state === FriendGame.Invited; text: qsTr("Beitreten"); onClicked: FriendGame.join() }
```

Everything can change with every signal `changed()`, only the times have their own, `timesChanged()`. The moves are in `GameSession`, like those of every game. `FriendGame.playing` tells whether this window plays, `GameAnalysis.locked` whether any window does.

Analysis in QML:

```qml
Button { text: qsTr("Analyse"); onClicked: GameAnalysis.start() }
ProgressBar { value: GameAnalysis.progress; visible: GameAnalysis.state === GameAnalysis.Running }
AppText { text: GameAnalysis.position.scoreText } // set followsBoard to evaluate without analyzing the game
Repeater {
    model: GameAnalysis.moves // row 0 is the start, row n the position after move n
    delegate: Item {
        required property moveEvaluation evaluation
        visible: evaluation.moveClass === MoveEvaluation.Blunder
    }
}
```

`GameAnalysis.moves.count(0, MoveEvaluation.Brilliant)` counts the moves of White, `count(1, …)` those of Black. Both values have to be read again after `progressChanged()`, which bundles results from the cache. `moves` reports every single one with `dataChanged()`. Unknown numbers are -1. A binding only does that if it really uses a property with this signal: `GameAnalysis.evaluatedCount > 0 ? GameAnalysis.moves.count(0, …) : 0`.

Coach in QML:

```qml
CoachText { text: Coach.comment.text; words: Coach.comment.words; visible: Coach.state === Coach.Ready }
Repeater { model: Coach.comment.squares } // from 0 for a1 to 63 for h8, for the board after the move
Repeater { model: Coach.comment.arrows } // from, to and kind: Effect, Reply or Better
Button { text: BestMove.text; onClicked: GameSession.follow(BestMove.path) } // Besser war Sf3, or Am besten ist Sf3
CoachText { text: Coach.summary; words: Coach.summaryWords } // empty until the whole game is evaluated
```

`GameAnalysis.moves.next(node, side, classes)` finds the next move of some classes, for one or both sides:

```qml
onClicked: GameSession.goTo(GameAnalysis.moves.next(GameSession.currentNode, -1, MoveClasses.important)) // -1 if there is none
```

The coach needs the evaluations that `GameAnalysis` has collected. `Coach::create()` passes them as a function, because they are replaced with every new game. The tests pass those of a file instead.

`Coach.state` tells why there is no comment: `NotFinished`, `Locked`, `NoMove` at the start, `TriedOut` for moves outside the game, `NotEvaluated` while the analysis is running.

A move with a small board only needs a path. `GameSession.follow()` adds the whole line to the game and shows the position that the path leads to:

```qml
PreviewButton {
    path: ({ node: GameSession.currentNode, moves: ["e2e4", "e7e5", "g1f3"], count: 2 }) // after 1. e4 e5
    onClicked: GameSession.follow(path)
}
```

`APP_VERSION` and `APP_ID` come from the top-level `CMakeLists.txt` as compile definitions.

## Chess logic (`core/`)

| File | Purpose |
|---|---|
| `rules/position.h` | `Position`: legal moves, `after()` a move, check, end of the game on the board, `fen()` |
| `rules/move.h`, `rules/piece.h`, `rules/square.h` | Basic types. Castling is a king move of two squares |
| `rules/ending.h` | `Ending` applies automatically, `DrawClaims` only once a player claims the draw |
| `rules/mating_material.h` | `hasMatingMaterial()`: can this side still win when the other one runs out of time? |
| `game/game.h` | `Game`: headers, result, tree of moves, comments, annotation glyphs, clock times, repetitions |
| `game/result.h` | `Result` and its text |
| `evaluation/score.h` | `Score`: centipawns or mate, from White's point of view |
| `evaluation/expected_points.h` | `expectedPoints()` of a score, depending on the rating |
| `evaluation/move_class.h` | `classify()` with the thresholds and the rules for special moves |
| `evaluation/sacrifice.h` | Recognizes offered pieces by calculating captures |
| `evaluation/accuracy.h` | Accuracy of moves and players |
| `evaluation/opening_book.h`, `evaluation/opening_list.h` | `isTheory()` and `findOpening()`, the list itself is generated by CMake |
| `evaluation/game_review.h` | Applies all of this to a `Game`: `reviewMove()`, `reviewAccuracy()`, `openingAt()` |
| `coach/explanation.h` | `explainMove()`: reasons, next step, punishment and better move as data |
| `coach/mistake.h` | `findMistake()`: what the player overlooked, and what the better move achieves |
| `coach/consequences.h` | What one side gets out of the next moves of a line, to compare two lines |
| `coach/game_summary.h` | `summarize()`: key moment and most frequent problem of each side |
| `coach/reason.h` | `Motif` and `Reason`, with the meaning of the pieces for every motif |
| `coach/effects.h` | Everything a move does, sorted by importance, and what goes together |
| `coach/drawbacks.h` | Damage that does not cost material at once |
| `coach/played_line.h`, `coach/material_gain.h` | A move with its line, and what it wins there |
| `coach/tactics.h`, `coach/threats.h`, `coach/exchanges.h`, `coach/king_play.h`, `coach/pawns.h`, `coach/endgame_king.h`, `coach/activity.h`, `coach/plans.h` | One function per motif |
| `coach/attacks.h`, `coach/loose_piece.h`, `coach/castling_rights.h`, `coach/standing.h` | Facts about a position |
| `notation/fen.h` | `readFen()` with the reason for a rejection |
| `notation/uci.h`, `notation/san.h` | Read and write moves. SAN is read tolerantly, but only unambiguous legal moves are accepted |
| `notation/pgn_reader.h`, `notation/pgn_tokenizer.h` | `readPgn()` returns all readable games and a list of issues |
| `notation/pgn_writer.h` | `writePgn()` |
| `notation/pgn_comparison.h` | `keepsEverything()`: whether a file can be replaced by what was read from it |
| `notation/nag.h` | Annotation glyphs such as `!?` |
| `notation/clock.h` | Clock times in `[%clk]` comments |

A new motif needs an entry in `Motif` at the place of its importance, a function that finds it in a `PlayedLine`, a call in `effectsOf()`, a sentence in `reason_text.cpp`, and a position with a counterexample in `tst_motifs.cpp`.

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
| `uci/uci_engine.*` | `Engine` through UCI, with limits and restart |
| `uci/uci_channel.h` | Connection used by `UciEngine`: `uci/process_channel.*` or `web/worker_channel.*` |
| `uci/uci_parser.*`, `uci/line_splitter.*` | Read the output of the engine |
| `uci/stockfish_path.*` | Location of the bundled program |
| `uci/memory_pages.*` | Whether a program fits the memory pages of the device |
| `uci/installed_engines.*` | Location of the versions that the user has added |
| `update/engine_updater.*` | `EngineUpdater`: looks for releases, installs and removes versions, one thing at a time |
| `update/update_settings.h` | Servers and limits, replaced by the tests |
| `update/release.*` | Reads the list of releases, names and pages of a release |
| `update/http_transfer.*` | Downloads from known servers, continues incomplete files |
| `update/verified_archive.*` | Compares the checksum and unpacks program and license text |
| `update/archive.*` | Rules for every archive. `tar_archive.*` with `gzip_reader.*` and `zip_archive.*` read the two formats |
| `update/folder_removal.*` | Deletes a folder without following links |
| `update/engine_trial.*` | Starts a new program and lets it find a move |
| `update/patient_rename.*` | Renames a folder as soon as nothing in it is in use |
| `update/update_error.h` | `UpdateError` with a code for the user interface |
| `embedded/embedded_engine.*`, `embedded/stockfish_runner.*` | `Engine` through the Stockfish library, the runner lives in its own thread |

Typical use:

```cpp
auto engine = createEngine();
connect(engine.get(), &Engine::updated, this, &View::showAnalysis);
engine->start();
engine->setOptions({.threads = 4, .hashMb = 256, .multiPv = 3});
engine->analyze({.fen = fen, .moves = {"e2e4"}}, {.depth = 20});
```

For a result that is the same on every device, use one thread and `{.nodes = 1'000'000}` as the limit. Before such a search the engine forgets all earlier ones.

To switch the variant, delete the engine and create a new one.

Installing a new version, only on the desktop:

```cpp
EngineUpdater updater;
connect(&updater, &EngineUpdater::checked, &updater, [&](const Release &newest) {
    if (isNewer(newest.version, "19"))
        updater.install(newest); // the app asks the user first
});
connect(&updater, &EngineUpdater::installed, this, &View::useVersion); // createEngine(version)
connect(&updater, &EngineUpdater::failed, this, &View::showError);
updater.check();
```

## Sources of games (`sources/`)

| File | Purpose |
|---|---|
| `game_source.h`, `game_source.cpp` | `GameSource`: one input for everything, owns the search and all requests |
| `source_error.h` | `SourceError` with a code for the user interface |
| `game_summary.h` | `GameSummary`: one game in an archive. Its enums are flags for the filter |
| `loaded_game.h` | `LoadedGame` and `LoadResult`: games ready to be shown and what could not be read |
| `input/input.*` | `readInput()` decides what a text is |
| `input/chesscom_link.*`, `input/username.*` | Forms of links and usernames |
| `input/text_games.*` | Turns PGN, FEN and archived games into `LoadResult`, refuses running games |
| `chesscom/http_client.*` | Sequential requests with retries, limits, cache and allowed servers |
| `chesscom/response_cache.*` | Answers on disk |
| `chesscom/chesscom_api.*` | One function per request, returns parsed answers |
| `chesscom/archive_parser.*`, `chesscom/game_info_parser.*` | Read the JSON of the public API and of the unofficial request |
| `chesscom/archive_month.h` | Month of an archive |
| `chesscom/game_finder.*` | Finds the game behind a link |
| `search/game_search.*` | `GameSearch`: list model with the games of a player |
| `search/game_filter.*` | `GameFilter` |

Typical use:

```cpp
GameSource source;
connect(&source, &GameSource::loaded, this, &Window::showGames);
connect(&source, &GameSource::failed, this, &Window::showError);
connect(&source, &GameSource::searchStarted, this, &Window::showSearch); // source.search() is the model
source.open(text);
source.openSearchResult(row); // a row of the model
```

`GameSearch` works directly as the model of a `ListView`. The roles are `opponent`, `color`, `outcome`, `reason`, `playerRating`, `opponentRating`, `playerAccuracy`, `opponentAccuracy`, `timeClass`, `baseSeconds`, `incrementSeconds`, `secondsPerMove`, `rated`, `endTime`, `link` and `variant`. Names come from strangers, so QML has to show them with `textFormat: Text.PlainText`.

A game that Chess.com aborted, for example at the end of a tournament, has no result. It can be opened, but `core::Game::isFinished()` is false.

## Rooms (`room/`)

| File | Purpose |
|---|---|
| `connection/connection.*` | Interface `Connection`, `discard()`, and `Dial` for new attempts |
| `time/time_source.h`, `time/system_time.*` | Interfaces `TimeSource` and `Alarm`, and the real time |
| `access/secret.*` | Creates, checks and compares secrets |
| `access/nickname.*` | `isNickname()`: length and allowed characters |
| `rules/live_game.*` | `LiveGame`: one running game with all rules |
| `rules/chess_clock.*`, `rules/time_control.h` | Both clocks of a game, limits of the time control |
| `rules/game_end.*` | `EndReason`, `GameEnd`, the result that follows, and whether an end fits the board |
| `protocol/message.h` | All messages as structures, `kProtocolVersion` |
| `protocol/json_format.*`, `protocol/fields.*` | Writes and strictly reads messages |
| `protocol/timing.h` | Time limits that both sides rely on |
| `fairplay/app_status.h` | What the app tells about itself, filled in by the app |
| `fairplay/witness.*`, `fairplay/referee.*` | Answers for a participant, questions and report on the side of the host |
| `fairplay/game_digest.*` | Checksum of a game |
| `host/room_host.*`, `host/room_terms.h` | `RoomHost`: seats, connections and the only valid state |
| `participant/participant.*` | `Participant`: one player, reconnects, decides about the lock |
| `participant/followed_game.*` | `FollowedGame`: the game as told by the host, checked move by move |
| `participant/access.h`, `participant/room_problem.h` | Secret and token, reasons for the end of the participation |
| `presentation/shared_view.*` | `SharedView`: place, marked squares and arrows of the leader, with limits |
| `presentation/shared_evaluation.*` | `SharedEvaluation`: scores and lines of one position, with limits |
| `presentation/presented_game.*` | The game of a presentation room: written as PGN, read and checked with `core/`, players, result and date for the invitation |
| `presentation/presentation_rules.*` | Host side: who leads, the epoch of the leadership, who started, who has to hear everything again |
| `presentation/followed_presentation.*` | Participant side: own role, requests that are not confirmed yet, view of the leader, pause and end |
| `presentation/presentation_state.h` | `PresentationState`: what the host tells about the presentation, active, leader, source, epoch, audience, who ended it |

Typical use:

```cpp
SystemTime time;
const QByteArray secret = createSecret(); // goes into the invitation
RoomHost host({.firstColor = ColorChoice::Random, .timeControl = TimeControl{3min, 2s}}, secret, time);
host.add(std::move(incomingConnection));

Participant participant(connectToHost, {.secret = secret}, readAppStatus, time);
connect(&participant, &Participant::changed, this, [&] {
    lockAnalysis(participant.isPlaying()); // first of all
    storeAccess(participant.isPlaying() ? participant.access() : Access{});
    show(participant);
});
participant.join("Anna"); // after the user has seen participant.greeting()
participant.move(move);
```

`participant.game()->game()` is a `core::Game` with names, time control, times and result. It has no date, the app adds that. `isFinished()` is false if there is no result, for example because the host has disappeared or the game was aborted. `game()` is null for a player who has joined after a game. If the other seat is taken then, both have to call `agreeToRematch()`. `clock()` has to be read again whenever the display is updated, because `changed()` does not report the running time. A declined offer is one that is gone from `drawOffer()` while the game goes on.

Names come from strangers, so they have to be shown as plain text.

A new message needs a structure in `message.h`, a function for writing and one for reading in `json_format.cpp`, a `handle()` on the side that receives it, and a new `kProtocolVersion`. A new check needs a field in `CheckAnswer`, the answer in `witness.cpp`, the comparison in `referee.cpp` and a counter in `PlayerChecks`.

## Connections (`connections/`)

| File | Purpose |
|---|---|
| `data/peer_description.*` | `PeerDescription` and `Candidate`: how an app can be reached, and whether that is valid |
| `data/connection_data.*` | `Offer` and `Answer` as bytes, `offerId()` |
| `exchange/exchange.h` | Interfaces `HostExchange` and `GuestExchange` |
| `exchange/text/text_exchange.*` | `TextHostExchange`, `TextGuestExchange`: the players pass on texts |
| `exchange/text/text_envelope.*`, `exchange/text/base62.*` | Form of the texts, finds them within other text |
| `exchange/text/text_problem.h` | Reasons why a text is of no use |
| `pairing/host_pairing.*`, `pairing/guest_pairing.*` | Connect with the other app, also after a loss |
| `pairing/pairing_problem.h`, `pairing/pairing_limits.h` | Reasons for a failure, time limits |
| `pairing/link.h` | Interface `Link`: the way to one other app |
| `pairing/link_connection.*` | `room::Connection` that uses a link |
| `pairing/message_chunks.*` | Splits large messages |
| `webrtc/create_link.h`, `webrtc/web_rtc_settings.h` | `createWebRtcLink()`, STUN server |
| `webrtc/session_description.*` | Writes and reads the descriptions that WebRTC needs (SDP) |
| `webrtc/candidate_choice.*` | Which addresses the other side gets to know |
| `webrtc/native/native_link.*` | `NativeLink` with libdatachannel |
| `webrtc/native/inbox.*`, `webrtc/native/certificate.*` | Way out of the threads of the library, own certificate |
| `webrtc/web/browser_link.*` | `BrowserLink`: `browser_link.js` talks to the browser, the C++ part translates |
| `local/local_connection.*` | `dialWithinApp()`: connection within the app |

The app of the host:

```cpp
const QByteArray secret = room::createSecret();
RoomHost host(terms, secret, time);
const auto add = [&](std::unique_ptr<room::Connection> connection) { host.add(std::move(connection)); };
Participant participant(dialWithinApp(add), {.secret = secret}, readAppStatus, time);

TextHostExchange texts;
HostPairing pairing(createWebRtcLink(Side::Host), texts, secret, add);
connect(&texts, &TextHostExchange::invitationReady, this, &Window::showInvitation); // to copy
connect(&pairing, &HostPairing::failed, this, &Window::showProblem);
pairing.invite();
showTextProblem(texts.enterAnswer(pastedText)); // empty if everything is fine
```

The app of the guest:

```cpp
TextGuestExchange texts;
GuestPairing pairing(createWebRtcLink(Side::Guest), texts);
connect(&texts, &TextGuestExchange::answerReady, this, &Window::showAnswer); // to copy
connect(&pairing, &GuestPairing::invited, this, [&](const QByteArray &secret) {
    if (!participant) // Every further one is for the same room.
        participant.emplace([&] { return pairing.dial(); }, Access{secret}, readAppStatus, time);
});
pairing.start(); // or start(access.secret) to come back after a restart of the app
showTextProblem(texts.enterInvitation(pastedText));
```

After a loss, `invitationReady` comes again with a new text. It is only needed if the guest does not come back by itself. The room and the participants have to be destroyed before the pairing, and the pairing before the exchange.

## CMake (`cmake/`)

| File | Purpose |
|---|---|
| `Compiler.cmake` | Language standard and warnings |
| `BundleQt.cmake` | Installs the required parts of Qt next to the app |
| `Installer.cmake` | Settings shared by all CPack packages |
| `AppleBundle.cmake` | App bundle for macOS and iOS |
| `DownloadPinned.cmake` | Downloads a file, tries again after a failure and compares the SHA-256 checksum. Used for everything that is loaded when configuring |
| `StockfishVersion.cmake` | Version and checksums of Stockfish, the only place to change them |
| `Stockfish.cmake` | Downloads and verifies Stockfish |
| `AndroidOpenSsl.cmake` | Builds OpenSSL for Android |
| `WebRtc.cmake`, `mbedtls/` | Downloads and builds libdatachannel with Mbed TLS, versions, checksums and settings |
| `LicenseTexts.cmake` | List of the license texts for every package |

## Tests (`tests/`)

| Test | Checks |
|---|---|
| `app/tst_window.cpp` | Every view and dialog loads without QML errors, shortcuts, going back, window placement |
| `app/tst_board.cpp` | Moves by click, drag, touch and keyboard, castling, promotion, illegal moves, drawings |
| `app/tst_moves.cpp` | Move list with variations, navigation, players, clocks and captured pieces |
| `app/tst_back.cpp` | Every page, question and mode closes on its own and in the right order, by gesture, swipe and button. The swipe against drags on the board and the graph, scrolling and buttons |
| `app/tst_incoming.cpp` | What other apps hand over: every kind of intent, hostile ones, slow files, names, the lock, the inbox of iOS |
| `app/tst_restart.cpp` | Games, place and view after the system has closed the app. Damaged files, repeated crashes, quitting without a question |
| `app/tst_load.cpp` | Loading and saving, damaged PGN and FEN, several games, clipboard, drag and drop |
| `app/tst_appearance.cpp` | Colors, stored settings, import of pieces |
| `app/tst_old_name_takeover.cpp` | Data of the former name: complete takeover, second start, nothing old, new data already there, abort at every step, failures and later attempts, a second window, addresses inside the settings, game running in the old app |
| `app/tst_themes.cpp` | Contrast of every theme in light and dark, highlights on every board, choice and changes |
| `app/tst_unsaved.cpp` | Question about unsaved moves before a new game, loading and quitting |
| `app/tst_search.cpp` | Search by name, loading more, filter, opening a game and going back, every message, links, keyboard and touch, every window size |
| `app/friend/tst_friend_game.cpp` | Games between two real windows with simulated time: click, drag, touch, keyboard, promotion, clocks, draws, resigning, rematch, interruptions, closing |
| `app/friend/tst_friend_lock.cpp` | Every way to help in every state of a game, in a second window, after restarts and crashes. The stored access, and what the fair play checks learn |
| `app/tst_unsaved_games.cpp` | `GameSession` without a window: every short order of steps and many long ones. No unsaved game disappears unless the user has given it up |
| `app/friend/tst_friend_questions.cpp` | The same through the windows: every question, every answer, and closing the window at that moment |
| `app/friend/tst_friend_saving.cpp` | The question before the first room, one file for every end of a game, crashes in between, failures, and every question before an unsaved game would be lost |
| `app/friend/tst_friend_connection.cpp` | The texts and the direct connection as the app uses them: a whole game over real WebRTC on 127.0.0.1, wrong and expired texts, no network, no way, coming back |
| `app/friend/tst_friend_view.cpp` | Every page in every window size with normal, large and wide text, keyboard, settings of the connection |
| `app/friend/tst_presentation.cpp` | Presentation between two real windows: after a game and of a loaded game, roles, hand over, take over, looking around, drawings, shared analysis, background, interruptions, refusals during a game, the bar in all views and window sizes, rematch, unsaved and other games, a flood of views, absence of the friend |
| `app/friend/tst_friend_text.cpp` | A sentence for every problem and every end that `room/` and `connections/` can report |
| `app/tst_edges.cpp` | Phones: nothing to read or touch lies below the camera or the bars of the system, colors reach the edges |
| `app/tst_layout.cpp` | Arrangement in all important window sizes, large text, rotation, safe areas |
| `app/screenshots.cpp`, `app/search_screenshots.cpp`, `app/analysis_screenshots.cpp`, `app/coach_screenshots.cpp`, `app/friend/friend_screenshots.cpp`, `app/friend/presentation_screenshots.cpp` | Not a test: pictures for people, see [Building](building.md#desktop) |
| `app/analysis/tst_game_analysis.cpp` | Course of the analysis with `engine/test_engine.cpp`: pause, crash, new game, lock, cache, use in QML |
| `app/analysis/tst_analysis_view.cpp` | Bar, symbols, overview, graph, variations, errors, lock and settings in the real window, every window size |
| `app/analysis/tst_analysis_cache.cpp` | Stored results, damaged and foreign files, size limit |
| `app/analysis/tst_several_engines.cpp` | Several engines at the same time: failures of single ones, pause, change of their number, lock, no process is left |
| `app/analysis/tst_opera_game.cpp` | The Opera Game from PGN to accuracy with the real Stockfish, the same classes on every device |
| `app/analysis/tst_stable_results.cpp` | The same results with one and four engines, under load, in another order and after interruptions, with the real Stockfish |
| `app/coach/tst_reason_text.cpp` | Grammar of every sentence with every piece and color, use with another language |
| `app/coach/tst_explanation_text.cpp` | Length and form of all texts of four historical games, some of them word by word |
| `app/coach/tst_coach.cpp` | Comment, squares, arrows and moves in the text, another language, silence for open games, positions, tried out moves and during the lock |
| `app/coach/tst_coach_view.cpp` | Coach, arrow, next key move and small board in the real window: every state and class, special moves, turned board, mouse, touch, keyboard, changing lines, new game, lock, every arrangement |
| `app/stockfish/tst_stockfish_versions.cpp` | Versions of Stockfish in the real window: question about the daily search, installation, every message, choice, removal, fallback to the bundled version, lock, every window size |
| `core/rules/` | Move generation against published perft results, special moves, ends of the game |
| `core/evaluation/` | Limits of every class, mates, sacrifices and counterexamples from historical games (`known_moves.h`), openings, accuracy against the tests of Lichess |
| `core/coach/tst_motifs.cpp` | Every motif with at least one position and one counterexample, mostly from historical games |
| `core/coach/tst_explanation.cpp`, `core/coach/tst_game_summary.cpp` | Selection of the reasons, causes of weak moves, missed and allowed mates, next steps, draws, finished games only |
| `core/coach/tst_random_games.cpp` | Random games and last moves of endgames with every length of the engine's line: attacks and material that the coach claims, checked again with the simple `plain_board.h` |
| `core/game/` | Tree of moves, repetitions, draw claims and when a game is finished |
| `core/notation/` | FEN, UCI, SAN and PGN, damaged and huge input, random changes with a fixed seed |
| `scripts/next-version-test.sh` | Calculation of the next version in temporary Git repositories |

C++ tests use Qt Test and run through CTest. The window test needs no screen, because it uses the `offscreen` platform and the software renderer. The script test runs separately:
| `engine/tst_position_check.cpp`, `engine/tst_uci_parser.cpp` | Form of positions, parsing of single lines |
| `engine/tst_uci_engine.cpp` | Protocol and failures against `engine/test_engine.cpp`, a small engine that can crash, hang or send rubbish |
| `engine/tst_stockfish.cpp` | Real Stockfish: mates, scores, variations, stopping, the same result for the same number of nodes everywhere. Runs as process, embedded library and browser variant with Node.js |
| `engine/tst_embedded_engine.cpp` | Damaged network, limits and destruction during a search |
| `engine/tst_create_engine.cpp` | Choice of the variant, location of the bundled program |
| `engine/update/tst_release.cpp` | Lists of releases with previews, strange tags and missing checksums |
| `engine/update/tst_archive.cpp` | Both formats with malicious paths, links, wrong sizes, damaged and random contents |
| `engine/update/tst_http_transfer.cpp` | Only encrypted connections to known servers, untrusted certificates. Creates a certificate with the program `openssl`, otherwise that part is skipped |
| `engine/update/tst_engine_updater.cpp` | Installation from a local server: redirects, checksums, interruptions, a disk that does not answer, no space, failing trials, links, several windows, cleaning up |
| `sources/input/` | All forms of input, PGN and FEN, running games |
| `sources/chesscom/` | Answers of Chess.com, cache, retries, redirects and limits |
| `sources/search/tst_game_search.cpp` | Loading of months, filter, failures, change of the player, offline |
| `sources/tst_game_source.cpp` | Links with and without the unofficial request, change and cancellation |
| `room/rules/tst_live_game.cpp` | Clock, every end of a game, offers, claims, results without mating material |
| `room/access/`, `room/time/`, `room/protocol/` | Secrets and nicknames, real alarm, every message and refused ones |
| `room/host/tst_joining.cpp` | Greeting, wrong secrets, third player, other versions, nonsense, limits, free seats |
| `room/tst_playing.cpp` | Two whole games between two apps, moves and time at the same moment, offers, rematch, leaving |
| `room/tst_interruptions.cpp` | Lost and frozen connections in every state, restarts, sleep of both sides, absence, and the lock in all of them |
| `room/presentation/tst_presentation.cpp` | Presentation between two participants: not during the game, roles, hand over, take over at the same moment, looking around, views in order, analysis only from its source, pause, interruptions, end, presentation rooms, dishonest hosts |
| `room/presentation/tst_presentation_format.cpp` | Every new message, limits of views, evaluations and presented games, and refused ones |
| `room/participant/tst_dishonest_host.cpp` | Everything a changed host could claim |
| `room/fairplay/tst_fair_play.cpp` | No hints in honest games with delay, interruptions and sleep, one hint for every difference, same report on both sides, switched off |
| `room/connection/tst_discarding.cpp` | Deleting both sides within a signal of their connection |
| `room/tst_random.cpp` | Nonsense to both sides, random games with failures that end the same for both |
| `room/tst_random_rooms.cpp` | Rooms with three games, slow and broken lines, restarts, sleeping devices, players who leave and join again. `ROOMS=1500 SEED=100000` in the environment runs more and others |
| `connections/data/`, `connections/exchange/` | Offers, answers and texts: every field out of range, cut off, exchanged, changed at random with a fixed seed, surrounded by other text, expired |
| `connections/pairing/` | Course of a pairing with an invented link: loss, return with old and new data, every failure. Splitting of messages |
| `connections/webrtc/tst_link.cpp` | Two real links over 127.0.0.1: order, large messages, wrong certificate and password, limits, closing and destroying at any moment |
| `connections/webrtc/tst_native_link.cpp` | Limits for waiting messages in both directions, settings of Mbed TLS |
| `connections/webrtc/tst_missing_certificate.cpp` | A guest without a certificate stays outside. Replaces a function of Mbed TLS with an option of the linker, so only on Linux |
| `connections/webrtc/tst_broken_handshake.cpp` | A guest that disappears during the handshake and comes back. Also only on Linux |
| `connections/webrtc/browser_link_test.mjs` | `browser_link.js` with an invented WebRTC in Node.js. Left out if Node.js is missing |
| `connections/webrtc/tst_room.cpp` | A whole game with `RoomHost`, two participants and texts, a game that goes on after a loss, and an invitation of a stranger in between |
| `connections/webrtc/tst_sleep.cpp` | A game over a real link whose other app is stopped, as a whole process or only its event loop. `SLEEP_SECONDS=120` in the environment waits as long as people do. Not on Windows |
| `connections/webrtc/tst_session_description.cpp`, `connections/local/` | Session descriptions, choice of the addresses, connection within the app |
| `packaging/tst_phone_manifests.cpp` | `AndroidManifest.xml` and `Info.plist.in`: well-formed, everything that Qt needs, file types, permissions |
| `cmake/tst_download_pinned.cmake` | Pinned downloads: success after failures, permanent failure, wrong checksum, a file that is already there |
| `scripts/next-version-test.sh` | Calculation of the next version in temporary Git repositories |

The tests of the user interface use `app/app_window.h`. It loads the real window, but keeps settings, windows and dialogs away from the desktop of the person who runs them. Requests to Chess.com fail at once, unless a test uses `app/fake_chesscom.h`, the local server with invented games.
The tests of a game against a friend open two windows with a data folder each (`app/friend/friend_window.h`). Most of them use rooms in memory with a short code (`memory_rooms.h`), those of the connection an invented network (`link_network.h`) or WebRTC.
The tests of the coach need no engine. `core/coach/games/` holds four historical games with the results of Stockfish for every position, `core/coach/analyzed_game.h` reads them. For the test in the real window, `app/coach/engine_script.h` lets the test engine answer with them.

The tests of the user interface use `app/app_window.h`. It loads the real window, but keeps settings, windows and dialogs away from the desktop of the person who runs them. `app/wide_font.h` makes the font of the system as wide as one of the widest, so that every system checks whether all texts fit.

The tests of new Stockfish versions use `engine/update/fake_github.h`, a local server with small archives that contain `engine/test_engine.cpp` or a script that starts it. They never contact GitHub.

The tests in `room/` use a simulated time (`simulated_time.h`) and a connection in memory with delay and failures (`memory_connection.h`). Nobody waits for real.

The tests in `connections/` need neither a network nor a STUN server.

The tests in `sources/` use a local HTTP server (`test_server.h`) and invented games (`fake_archive.h`). They never contact Chess.com.

The test code itself is compiled without optimization, which saves more time than it costs.

The tests with the real Stockfish are reported as skipped if the build does not include it.

C++ tests use Qt Test and run through CTest. They need no screen, because they use the `offscreen` platform and the software renderer. The script test runs separately:

```bash
tests/scripts/next-version-test.sh
```

## Scripts

| Script | Purpose | Run again |
|---|---|---|
| `scripts/check.sh` | Checks the scripts, builds the app and runs all tests | before every push |
| `scripts/third_party_licenses.py <Qt version>` | Collects third-party license texts into `licenses/third-party.txt` and `licenses/third-party-android.txt` | after changing the version of Qt, Stockfish or libdatachannel or the modules in use |
| `scripts/raster_icons.py` | Generates the platform icons in `packaging/` from `assets/icons/app.svg`, needs `rsvg-convert` and `magick` | after changing the icon |
| `.github/scripts/next-version.sh` | Prints the next version, empty if there is nothing to release | – |

## Conventions

- Every source file starts with `SPDX-License-Identifier: GPL-3.0-or-later`.
- Comments and commit messages are in English. Comments explain why, not what.
- One responsibility per file, named after its contents. No collective files such as `utils`.
- CMake lists source files explicitly.
- Core functions and fixed bugs have a test.
