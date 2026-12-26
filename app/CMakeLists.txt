# SPDX-License-Identifier: GPL-3.0-or-later

set(qml_files
  qml/Main.qml
  qml/analysis/AnalysisPage.qml
  qml/analysis/AnalysisStatus.qml
  qml/analysis/ClassIcon.qml
  qml/analysis/ClassRow.qml
  qml/analysis/DrawingTools.qml
  qml/analysis/EngineLine.qml
  qml/analysis/EngineLines.qml
  qml/analysis/EvaluationGraph.qml
  qml/analysis/GameOverview.qml
  qml/analysis/LevelChoice.qml
  qml/analysis/MoveButton.qml
  qml/analysis/MoveClasses.qml
  qml/analysis/MoveControls.qml
  qml/analysis/MoveList.qml
  qml/analysis/MoveRow.qml
  qml/analysis/MoveVerdict.qml
  qml/analysis/PanelTabs.qml
  qml/analysis/StartAgainButton.qml
  qml/analysis/VariationRow.qml
  qml/board/AutomaticArrows.qml
  qml/board/Board.qml
  qml/board/BoardArrow.qml
  qml/board/BoardPiece.qml
  qml/board/BoardSquare.qml
  qml/board/BoardView.qml
  qml/board/EvaluationBar.qml
  qml/board/PlayerRow.qml
  qml/board/PromotionChooser.qml
  qml/coach/BestMoveNote.qml
  qml/coach/CoachBubble.qml
  qml/coach/CoachButton.qml
  qml/coach/CoachButtons.qml
  qml/coach/CoachPanel.qml
  qml/coach/CoachText.qml
  qml/controls/AppButton.qml
  qml/controls/AppText.qml
  qml/controls/AppTextField.qml
  qml/controls/FocusRing.qml
  qml/controls/HintText.qml
  qml/controls/Icon.qml
  qml/controls/IconButton.qml
  qml/controls/MessageBox.qml
  qml/controls/ProgressLine.qml
  qml/controls/ScrollColumn.qml
  qml/controls/ScrollPage.qml
  qml/controls/SectionHeading.qml
  qml/controls/SwitchRow.qml
  qml/controls/WindowPopup.qml
  qml/friend/CheckTexts.qml
  qml/friend/ConnectPage.qml
  qml/friend/DirectSettings.qml
  qml/friend/FriendPage.qml
  qml/friend/FriendQuestion.qml
  qml/friend/FriendSettingsPage.qml
  qml/friend/FriendText.qml
  qml/friend/GameNotice.qml
  qml/friend/JoinPage.qml
  qml/friend/KeepQuestion.qml
  qml/friend/LobbyPage.qml
  qml/friend/NameField.qml
  qml/friend/NoticePage.qml
  qml/friend/NumberField.qml
  qml/friend/OverPage.qml
  qml/friend/PassOnText.qml
  qml/friend/PresentPage.qml
  qml/friend/PlayPage.qml
  qml/friend/RoomTerms.qml
  qml/friend/StepRow.qml
  qml/load/FileDialogs.qml
  qml/load/DeleteLostQuestion.qml
  qml/load/DropTarget.qml
  qml/load/GameChoice.qml
  qml/load/LoadPage.qml
  qml/load/LoadingNotice.qml
  qml/load/LostGames.qml
  qml/load/OverwriteQuestion.qml
  qml/load/QuestionBox.qml
  qml/load/RecentPlayers.qml
  qml/load/UnsavedQuestion.qml
  qml/load/UsernameQuestion.qml
  qml/menu/AppMenu.qml
  qml/menu/AppMenuBar.qml
  qml/menu/AppMenuItem.qml
  qml/menu/Command.qml
  qml/menu/Commands.qml
  qml/menu/MenuLine.qml
  qml/menu/RecentGamesMenu.qml
  qml/navigation/NavigationBar.qml
  qml/navigation/NavigationButton.qml
  qml/presentation/PresentationBar.qml
  qml/preview/MoveLink.qml
  qml/preview/PreviewBoard.qml
  qml/preview/PreviewButton.qml
  qml/search/EmptyResults.qml
  qml/search/FilterButton.qml
  qml/search/FilterOption.qml
  qml/search/FilterSheet.qml
  qml/search/FilterSummary.qml
  qml/search/QuickFilters.qml
  qml/search/SearchPage.qml
  qml/search/SearchResult.qml
  qml/search/SearchStatus.qml
  qml/settings/AnalysisSettingsPage.qml
  qml/settings/AppearancePage.qml
  qml/settings/ChoiceButton.qml
  qml/settings/ChoiceTile.qml
  qml/settings/ColorRow.qml
  qml/settings/ThemeTile.qml
  qml/theme/Backdrop.qml
  qml/theme/Theme.qml
)
if(ENGINE_UPDATES)
  list(APPEND qml_files
    qml/stockfish/DailyCheckQuestion.qml
    qml/stockfish/InstalledVersion.qml
    qml/stockfish/StockfishLink.qml
    qml/stockfish/StockfishPage.qml
    qml/stockfish/StockfishQuestion.qml
    qml/stockfish/UpdateStatus.qml
  )
  set(update_sources
    src/stockfish/stockfish_versions.cpp
    src/stockfish/stockfish_versions.h
    src/stockfish/update_error_text.cpp
    src/stockfish/update_error_text.h
  )
endif()
if(ANDROID)
  set(phone_sources src/load/android_intents.cpp src/load/android_intents.h
    src/settings/activity_background.cpp src/settings/activity_background.h)
endif()
set_source_files_properties(qml/theme/Theme.qml qml/analysis/MoveClasses.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# A library, so that the tests load the same window as the app.
qt_add_library(OwlMateUi STATIC)
qt_add_qml_module(OwlMateUi
  URI OwlMate
  QML_FILES ${qml_files}
  SOURCES
    src/analysis/analysis_cache.cpp
    src/analysis/analysis_cache.h
    src/analysis/analysis_level.cpp
    src/analysis/analysis_level.h
    src/analysis/analysis_settings.cpp
    src/analysis/analysis_settings.h
    src/analysis/analyzer_pool.cpp
    src/analysis/analyzer_pool.h
    src/analysis/engine_error_text.cpp
    src/analysis/engine_error_text.h
    src/analysis/engine_provider.h
    src/analysis/engine_result.cpp
    src/analysis/engine_result.h
    src/analysis/game_analysis.cpp
    src/analysis/game_analysis.h
    src/analysis/move_evaluation_model.cpp
    src/analysis/move_evaluation_model.h
    src/analysis/move_preview.cpp
    src/analysis/move_preview.h
    src/analysis/position_analyzer.cpp
    src/analysis/position_analyzer.h
    src/analysis/position_evaluation.cpp
    src/analysis/position_evaluation.h
    src/application.cpp
    src/application.h
    src/board/board_drawing.cpp
    src/board/board_drawing.h
    src/board/board_model.cpp
    src/board/board_model.h
    src/board/piece_name.cpp
    src/board/piece_name.h
    src/coach/best_move.cpp
    src/coach/best_move.h
    src/coach/board_hints.cpp
    src/coach/board_hints.h
    src/coach/coach.cpp
    src/coach/coach.h
    src/coach/coach_comment.h
    src/coach/explanation_text.cpp
    src/coach/explanation_text.h
    src/coach/move_links.cpp
    src/coach/move_links.h
    src/coach/move_name.cpp
    src/coach/move_name.h
    src/coach/noun_phrase.cpp
    src/coach/noun_phrase.h
    src/coach/reason_text.cpp
    src/coach/reason_text.h
    src/coach/summary_text.cpp
    src/coach/summary_text.h
    src/friend/direct/connection_problem_text.cpp
    src/friend/direct/connection_problem_text.h
    src/friend/direct/direct_guest.cpp
    src/friend/direct/direct_guest.h
    src/friend/direct/direct_host.cpp
    src/friend/direct/direct_host.h
    src/friend/direct/direct_rooms.cpp
    src/friend/direct/direct_rooms.h
    src/friend/direct/local_network.cpp
    src/friend/direct/local_network.h
    src/friend/direct/privacy_text.cpp
    src/friend/direct/privacy_text.h
    src/friend/direct/stun_setting.cpp
    src/friend/direct/stun_setting.h
    src/friend/foreground_watch.cpp
    src/friend/foreground_watch.h
    src/friend/friend_game.cpp
    src/friend/friend_game.h
    src/friend/friend_game_archive.cpp
    src/friend/friend_game_archive.h
    src/friend/friend_game_lock.cpp
    src/friend/friend_game_lock.h
    src/friend/live_clock.cpp
    src/friend/live_clock.h
    src/friend/room_step.h
    src/friend/room_text.cpp
    src/friend/room_text.h
    src/friend/room_way.h
    src/friend/stored_seat.cpp
    src/friend/stored_seat.h
    src/game/game_file.h
    src/game/game_session.cpp
    src/game/game_session.h
    src/game/kept_game.h
    src/game/move_list_model.cpp
    src/game/move_list_model.h
    src/game/move_path.cpp
    src/game/move_path.h
    src/game/move_text.cpp
    src/game/move_text.h
    src/game/player.cpp
    src/game/player.h
    src/game/running_game.cpp
    src/game/running_game.h
    src/game/session_keeper.cpp
    src/game/session_keeper.h
    src/game/session_store.cpp
    src/game/session_store.h
    src/load/file_content.cpp
    src/load/file_content.h
    src/load/file_open_listener.cpp
    src/load/file_open_listener.h
    src/load/game_choice_model.cpp
    src/load/game_choice_model.h
    src/load/game_loader.cpp
    src/load/game_loader.h
    src/load/game_saver.cpp
    src/load/game_saver.h
    src/load/incoming_games.cpp
    src/load/incoming_games.h
    src/load/pgn_file_name.cpp
    src/load/pgn_file_name.h
    src/load/problem_text.cpp
    src/load/problem_text.h
    src/load/received_file_name.cpp
    src/load/received_file_name.h
    src/load/recent_games.cpp
    src/load/recent_games.h
    src/load/save_obstacle.cpp
    src/load/save_obstacle.h
    src/load/source_error_text.cpp
    src/load/source_error_text.h
    src/load/text_encoding.cpp
    src/load/text_encoding.h
    src/menu/key_names.cpp
    src/menu/key_names.h
    src/menu/mac_menu_names.cpp
    src/menu/mac_menu_names.h
    src/navigation/edge_swipe.cpp
    src/navigation/edge_swipe.h
    src/pieces/drawing_effort.cpp
    src/pieces/drawing_effort.h
    src/pieces/piece_image_provider.cpp
    src/pieces/piece_image_provider.h
    src/pieces/piece_import.cpp
    src/pieces/piece_import.h
    src/pieces/piece_sets.cpp
    src/pieces/piece_sets.h
    src/pieces/svg_check.cpp
    src/pieces/svg_check.h
    src/presentation/presentation.cpp
    src/presentation/presentation.h
    src/presentation/shared_analysis.cpp
    src/presentation/shared_analysis.h
    src/presentation/shared_board.cpp
    src/presentation/shared_board.h
    src/search/filter_draft.cpp
    src/search/filter_draft.h
    src/search/game_text.cpp
    src/search/game_text.h
    src/search/player_search.cpp
    src/search/player_search.h
    src/search/recent_players.cpp
    src/search/recent_players.h
    src/search/search_results.cpp
    src/search/search_results.h
    src/settings/app_theme.cpp
    src/settings/app_theme.h
    src/settings/appearance.cpp
    src/settings/appearance.h
    src/settings/contrast.cpp
    src/settings/contrast.h
    src/settings/old_name_takeover.cpp
    src/settings/old_name_takeover.h
    src/settings/theme_catalog.cpp
    src/settings/theme_catalog.h
    src/settings/tinted_image_provider.cpp
    src/settings/tinted_image_provider.h
    src/settings/window_placement.cpp
    src/settings/window_placement.h
    ${update_sources}
    ${phone_sources}
)

set(icons
  coach.svg
  logo.svg
  analysis/best-move.svg
  analysis/overview.svg
  analysis/pause.svg
  analysis/retry.svg
  analysis/settings.svg
  analysis/start.svg
  classification/best.svg
  classification/blunder.svg
  classification/book.svg
  classification/brilliant.svg
  classification/excellent.svg
  classification/good.svg
  classification/great.svg
  classification/inaccuracy.svg
  classification/miss.svg
  classification/mistake.svg
  controls/check.svg
  controls/close.svg
  controls/expand.svg
  drawing/clear.svg
  drawing/draw.svg
  navigation/first.svg
  navigation/flip.svg
  navigation/last.svg
  navigation/next.svg
  navigation/previous.svg
  friend/low-time.svg
  friend/resign.svg
  search/aborted.svg
  search/draw.svg
  search/filter.svg
  search/loss.svg
  search/win.svg
  views/analysis.svg
  views/appearance.svg
  views/friend.svg
  views/load.svg
)
list(TRANSFORM icons PREPEND "${PROJECT_SOURCE_DIR}/assets/icons/")
foreach(set IN ITEMS soft angular)
  foreach(piece IN ITEMS wK wQ wR wB wN wP bK bQ bR bB bN bP)
    list(APPEND pieces "${PROJECT_SOURCE_DIR}/assets/pieces/${set}/${piece}.svg")
  endforeach()
endforeach()
foreach(motif IN ITEMS berries dunes facets forest grain stars waves)
  list(APPEND backdrops "${PROJECT_SOURCE_DIR}/assets/backdrops/${motif}.svg")
endforeach()
qt_add_resources(OwlMateUi assets
  PREFIX /
  BASE "${PROJECT_SOURCE_DIR}/assets"
  FILES ${icons} ${pieces} ${backdrops} "${PROJECT_SOURCE_DIR}/assets/games/opera.pgn"
)

target_compile_definitions(OwlMateUi PRIVATE APP_VERSION="${PROJECT_VERSION}" APP_ID="${APP_ID}")
target_include_directories(OwlMateUi PUBLIC src)
# The code that Qt generates for the QML types includes their headers without the folder.
foreach(folder IN ITEMS analysis board coach friend friend/direct game load menu navigation pieces presentation search settings)
  target_include_directories(OwlMateUi PRIVATE src/${folder})
endforeach()
target_link_libraries(OwlMateUi PUBLIC Qt6::Quick OwlMateEngine OwlMateSources
  OwlMateRoom OwlMateConnections OwlMateCore PRIVATE Qt6::Svg)
if(ENGINE_UPDATES)
  target_compile_definitions(OwlMateUi PRIVATE ENGINE_UPDATES)
  target_include_directories(OwlMateUi PRIVATE src/stockfish)
  target_link_libraries(OwlMateUi PUBLIC OwlMateEngineUpdate)
endif()
if(EMSCRIPTEN)
  # Offers files as a download. Qt has no public function for that outside of Qt Widgets.
  find_package(Qt6 6.12 REQUIRED COMPONENTS GuiPrivate)
  target_link_libraries(OwlMateUi PRIVATE Qt6::GuiPrivate)
endif()

qt_add_executable(OwlMate src/main.cpp)
target_link_libraries(OwlMate PRIVATE OwlMateUi OwlMateUiplugin)

if(ANDROID)
  set(platform android)
elseif(IOS)
  set(platform ios)
elseif(EMSCRIPTEN)
  set(platform web)
elseif(APPLE)
  set(platform macos)
elseif(WIN32)
  set(platform windows)
else()
  set(platform linux)
endif()
include(LicenseTexts)
# Via include, because Qt evaluates the app's properties at the end of this folder.
include("${PROJECT_SOURCE_DIR}/packaging/${platform}/package.cmake")
