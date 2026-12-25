// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Window

ApplicationWindow {
    id: root

    // On phones and in the browser the system determines the size.
    readonly property bool desktop: !["android", "ios", "wasm"].includes(Qt.platform.os)
    // Only tests change it.
    property bool phone: ["android", "ios"].includes(Qt.platform.os)

    // Large text needs the layout of a smaller window.
    readonly property real textWidth: width / Theme.scale
    readonly property bool lyingPhone: width > height && height < 500
    // Board above, everything else below, navigation at the bottom
    readonly property bool stacked: !lyingPhone && textWidth <= 980
    readonly property bool iconsOnly: lyingPhone || textWidth <= 1120

    // Name of the view next to or below the board: analysis, load, friend, appearance, analysisSettings, stockfish or
    // friendSettings
    property string view: "analysis"
    // Where every way back ends. A running game against a friend is never out of reach.
    readonly property string home: FriendGame.playing ? "friend" : "analysis"
    // The view belongs to the game on the board, so both are always visible together.
    readonly property bool showsGame: view === "analysis" || (view === "friend" && friendPage.showsBoard)
    // Height of the keyboard on the screen, which covers the lower part of the window
    property real keyboardHeight: Qt.inputMethod.visible
        ? Qt.inputMethod.keyboardRectangle.height / (Qt.platform.os === "android" ? Screen.devicePixelRatio : 1) : 0

    readonly property bool canGoBack: GameSession.promotionSquare >= 0 || GameLoader.choices.count > 0
        || view !== home || friendPage.reconnecting || coversBoard || actions.draw.checked || returnsToResults
    // The game was opened from the results of the search, so going back leads there. Only once,
    // otherwise the back gesture could never leave the app.
    property bool returnsToResults: false
    // Overview and variations are shown instead of the board, because there is no space below it.
    property bool wantsOverview: false
    property bool choseMove: false
    readonly property bool coversBoard: wantsOverview && content.tight && view === "analysis" && !GameAnalysis.locked
    onViewChanged: {
        if (view === "load")
            returnsToResults = false;
        if (view !== "analysis" || !GameSession.live)
            return;
        if (FriendGame.playing)
            view = "friend";
        else
            FriendGame.openInAnalysis();
    }

    // An open question, menu or choice of a piece comes first.
    readonly property bool shortcutsApply: !actions.blocked && !menu.open && GameSession.promotionSquare < 0

    readonly property bool typing: activeFocusItem instanceof TextInput || activeFocusItem instanceof TextEdit
    // Otherwise a text field of another view would still take the keys.
    readonly property bool focusIsHidden: activeFocusItem !== null && !activeFocusItem.visible
    onFocusIsHiddenChanged: if (focusIsHidden) Qt.callLater(contentItem.forceActiveFocus)

    // The window closes as soon as the friend knows that the room is closed.
    property bool sayingGoodbye: false
    // The user has already decided to close the window, so it is no back gesture.
    property bool quits: false

    function quit() {
        quits = true;
        close();
        quits = false;
    }

    // The game on the board is saved or given up, so what the question has interrupted goes on.
    function proceed() {
        pause.restart();
        if (GameSession.replacementPending)
            GameLoader.confirmReplacement();
        else
            GameSession.settle();
    }

    // Closes the topmost of the things that cover the board or change its behavior.
    function goBack() {
        if (GameSession.promotionSquare >= 0)
            GameSession.cancelPromotion();
        else if (GameLoader.choices.count > 0)
            GameLoader.dismissChoices();
        else if (view === "load" && GameLoader.usernameNeeded)
            GameLoader.cancel();
        else if (view === "load" && loadPage.showsResults)
            loadPage.leaveResults();
        else if (view === "stockfish")
            view = "analysisSettings";
        else if (view === "friendSettings")
            view = "friend";
        else if (view !== home)
            view = home;
        else if (friendPage.reconnecting)
            friendPage.reconnecting = false;
        else if (coversBoard)
            wantsOverview = false;
        else if (actions.draw.checked)
            actions.draw.checked = false;
        else if (returnsToResults)
            showResults();
    }

    function showResults() {
        loadPage.showsResults = true;
        view = "load";
    }

    // Several windows can be open, and saving may replace the file. So it says which one this is.
    title: !GameSession.fileName ? "SchachAnalyse"
        : (GameSession.modified ? qsTr("%1 (geändert) – SchachAnalyse") : qsTr("%1 – SchachAnalyse")).arg(GameSession.fileName)
    width: 1360
    height: 860
    minimumWidth: desktop ? 480 : 0
    minimumHeight: desktop ? 640 : 0
    visible: true
    color: Theme.window

    bottomPadding: Math.max(SafeArea.margins.bottom, keyboardHeight)

    palette {
        window: Theme.panel
        windowText: Theme.ink
        base: Theme.window
        text: Theme.ink
        button: Theme.raised
        buttonText: Theme.ink
        mid: Theme.line
        dark: Theme.dim
        highlight: Theme.accent
        highlightedText: Theme.accentInk
        toolTipBase: Theme.panel
        toolTipText: Theme.ink
    }

    menuBar: AppMenuBar {
        id: menu

        commands: actions
        // Some functions are only here, so on the desktop it never disappears. Phones and narrow browsers have none.
        visible: root.desktop ? root.width >= 480 && !root.lyingPhone : !(root.phone || root.stacked || root.lyingPhone)
    }

    // Puts the own pieces of a game against a friend at the lower side.
    function turnBoardForGame() {
        board.showFrom(FriendGame.ownBlack ? GameLoader.BlackSide : GameLoader.WhiteSide);
    }

    Component.onCompleted: {
        if (desktop)
            WindowPlacement.restore(root);
        // The app was closed during a game.
        if (FriendGame.playing) {
            view = "friend";
            turnBoardForGame();
        }
    }
    onClosing: close => {
        // The back gesture of Android closes the window.
        if (phone && canGoBack && !quits) {
            goBack();
            close.accepted = false;
            return;
        }
        if (FriendGame.playing && !FriendGame.takenOver) {
            friendQuestion.ask("quit");
            close.accepted = false;
            return;
        }
        // Every game that would be lost comes on the board with a question. One that goes on at another place is not.
        if (!GameSession.mayQuit(FriendGame.takenOver)) {
            close.accepted = false;
            return;
        }
        if ((FriendGame.roomOpen && !FriendGame.takenOver) || FriendGame.closing) {
            sayingGoodbye = true;
            FriendGame.leave();
            close.accepted = false;
            return;
        }
        if (desktop)
            WindowPlacement.store(root);
    }

    Binding {
        target: Theme
        property: "touchLayout"
        value: root.phone || root.stacked || root.lyingPhone
    }

    Commands {
        id: actions

        // Without a dialog for saving there is still copying.
        save.enabled: dialogs.canSave && !blocked
        blocked: GameSession.asks || overwriteQuestion.visible || friendQuestion.visible || FriendGame.decisionNeeded || dialogs.choosing || loadPage.filterOpen || (stockfishPage.item?.asking ?? false)
        desktop: root.desktop
        bottomSide: board.flipped ? 1 : 0
        listening: root.shortcutsApply && !root.typing
        onOpenRequested: dialogs.open()
        onSaveRequested: dialogs.save()
        onSaveAsRequested: dialogs.saveAs()
        onInputRequested: {
            root.view = "load";
            loadPage.focusInput();
        }
        onFriendRequested: root.view = "friend"
        onPresentRequested: {
            friendPage.presenting = true;
            root.view = "friend";
        }
        onFriendSettingsRequested: root.view = "friendSettings"
        onLeavingRequested: GameSession.intend(GameSession.LeaveRoom)
        onGivingUpRequested: what => friendQuestion.ask(what)
        onResultsRequested: root.showResults()
        onFilterRequested: {
            root.showResults();
            loadPage.openFilter();
        }
        onAppearanceRequested: root.view = "appearance"
        onAnalysisSettingsRequested: root.view = "analysisSettings"
        onStockfishRequested: root.view = "stockfish"
        onTabRequested: name => {
            root.view = root.home;
            root.wantsOverview = content.tight && name !== "moves";
            analysisPage.show(name);
        }
        onFlipRequested: board.flip()
        onFullScreenRequested: WindowPlacement.toggleFullScreen(root)
        onQuitRequested: root.close()
    }
    Shortcut {
        sequences: ["Escape", "Back"]
        // Otherwise the back gesture has to reach the system, which leaves the app.
        enabled: root.shortcutsApply && root.canGoBack
        onActivated: root.goBack()
    }

    Connections {
        target: GameLoader

        function onInputNeeded() {
            root.view = "load";
        }
        function onSearchStarted() {
            root.showResults();
        }
        function onRefused(reason) {
            problem.text = reason;
        }
        function onGameShown(bottomSide) {
            root.returnsToResults = GameLoader.fromSearch;
            if (!GameSession.live)
                board.showFrom(bottomSide);
        }
    }
    Connections {
        target: GameSession

        function onGameChanged() {
            root.view = GameSession.live ? "friend" : "analysis";
            root.wantsOverview = false;
            problem.text = "";
            overwriteQuestion.close();
        }
        // The move that was chosen has to be visible. While dragging through the graph, it has to stay, though.
        function onPositionChanged() {
            if (analysisPage.choosing)
                root.choseMove = true;
            else
                root.wantsOverview = false;
        }
        function onAsked() {
            if (!pause.running)
                question.open();
        }
        function onAsksChanged() {
            if (!GameSession.asks)
                question.close();
        }
        function onSettled(intention) {
            if (intention === GameSession.LeaveRoom)
                FriendGame.leave();
            else if (intention === GameSession.Quit)
                root.quit();
        }
    }

    Connections {
        target: GameAnalysis

        function onLockedChanged() {
            if (GameAnalysis.locked && ["load", "analysisSettings", "stockfish"].includes(root.view))
                root.view = root.home;
        }
    }
    Connections {
        target: FriendGame

        function onGameBegun() {
            overwriteQuestion.close(); // It would be about another game now.
            actions.draw.checked = false;
            root.view = "friend";
            root.turnBoardForGame();
            // The player may be waiting in another program.
            root.alert(0);
        }
        function onTextEntered() {
            root.view = "friend";
            if (!friendPage.takesText)
                problem.text = FriendGame.textProblem;
        }
        function onOpenedInAnalysis() {
            root.view = "analysis";
            if (!GameSession.asks)
                root.turnBoardForGame();
        }
        function onChanged() {
            if (!root.sayingGoodbye || FriendGame.closing)
                return;
            root.sayingGoodbye = false;
            // This may come from within onClosing.
            Qt.callLater(root.quit);
        }
    }
    Connections {
        target: Presentation

        function onBegun() {
            actions.draw.checked = false;
            root.view = "analysis";
            root.alert(0);
        }
    }
    Connections {
        target: BestMove

        // The arrow is on the board.
        function onShownChanged() {
            root.wantsOverview = false;
        }
    }
    Connections {
        // Saves the battery while the app is not visible.
        property bool interrupted: false

        target: Application
        enabled: root.phone

        function onStateChanged() {
            if (Application.state === Qt.ApplicationActive) {
                if (interrupted && GameAnalysis.state === GameAnalysis.Paused)
                    GameAnalysis.start();
                interrupted = false;
            } else if (GameAnalysis.state === GameAnalysis.Running) {
                interrupted = true;
                GameAnalysis.pause();
            }
        }
    }

    FileDialogs {
        id: dialogs

        onSaved: reason => {
            if (question.visible && !reason)
                root.proceed();
            else if (question.visible)
                question.cancelChosen();
            problem.text = reason; // Last, because another game on the board clears it.
        }
        onOverwriteQuestioned: reason => overwriteQuestion.ask(reason)
        onPiecesImported: reason => {
            appearancePage.importProblem = reason;
            if (!reason)
                Appearance.pieceSet = "imported";
        }
    }

    UnsavedQuestion {
        id: question

        canSave: dialogs.canSave
        leaving: GameSession.quitting
        // Stays open behind the file dialog, in case that is cancelled.
        onSaveChosen: {
            if (canSave) {
                dialogs.save();
            } else {
                GameSaver.copy();
                root.proceed();
            }
        }
        onDiscardChosen: root.proceed()
        onCancelChosen: GameSession.stay()
    }
    // Two questions can follow each other. A double click must not answer both.
    Timer {
        id: pause

        interval: Application.styleHints.mouseDoubleClickInterval
        onTriggered: if (GameSession.asks) question.open()
    }

    FriendQuestion {
        id: friendQuestion

        onConfirmed: about => {
            if (about === "resign")
                FriendGame.resign();
            else if (about === "leave")
                FriendGame.leave();
            else {
                pause.restart();
                FriendGame.leave();
                root.quit();
            }
        }
    }
    KeepQuestion {}

    // Above the question about unsaved moves, which stays open if this one is cancelled.
    OverwriteQuestion {
        id: overwriteQuestion

        onOverwriteChosen: dialogs.overwrite()
        onSaveAsChosen: dialogs.saveAs()
    }

    Backdrop {
        x: root.stacked ? 0 : navigation.width
        width: parent.width - x
        height: parent.height
        surfaces: Appearance.surfaces
        // On a phone the board fills the screen.
        motif: root.stacked || root.lyingPhone ? "" : Appearance.theme.motif
    }
    NavigationBar {
        id: navigation

        x: 0
        y: root.stacked ? parent.height - height : 0
        width: root.stacked ? parent.width : implicitWidth
        height: root.stacked ? implicitHeight : parent.height
        // Leaves the space to the text field.
        visible: !(root.stacked && root.keyboardHeight > 0)
        atBottom: root.stacked
        iconsOnly: root.iconsOnly && !root.stacked
        current: ["analysisSettings", "stockfish"].includes(root.view) ? "analysis" : root.view === "friendSettings" ? "friend" : root.view
        showsResults: loadPage.showsResults
        onChosen: view => root.view = view
    }

    Item {
        id: content

        readonly property real gap: root.stacked || root.lyingPhone ? 8 : 16
        // A running presentation shows its bar at the top of the panel, in addition to the page.
        readonly property real presentationSpace: root.stacked ? panel.barSpace : 0
        // The rest of the height belongs to the board.
        readonly property real panelMinimum: presentationSpace + (root.showsGame ? Math.max(Theme.px(110) + 80, height * (FriendGame.state === FriendGame.Over && root.view === "friend" ? 0.4 : 0.33))
                                                                                 : height * 0.5)
        // With little space, controls and one move are enough, so that the board stays usable.
        readonly property real panelSmallest: root.view === "analysis" ? Theme.px(40) + 72 + presentationSpace
            : !root.showsGame ? panelMinimum
            : FriendGame.state === FriendGame.Playing ? friendPage.smallestHeight + 2 * panel.inset + 2 * gap + presentationSpace
            : Math.max(140, height * 0.28) + presentationSpace
        readonly property real boardUsable: Math.min(280, width - 2 * gap)
        readonly property bool dense: height - (root.stacked ? panelSmallest : gap) - 2 * Theme.px(root.lyingPhone ? 36 : 44) < boardUsable

        // Height of the space for moves and results while the board is visible
        readonly property real besideBoard: height - 2 * gap - (root.stacked ? board.height : 0) - 2 * panel.inset - panel.reserved - panel.barSpace
        readonly property bool tight: besideBoard < Theme.px(230)

        x: root.stacked ? 0 : navigation.width
        width: parent.width - x
        height: parent.height - (root.stacked && navigation.visible ? navigation.height : 0)

        BoardView {
            id: board

            // Seven buttons have to fit into the panel. On a lying phone the board leaves enough space for that.
            readonly property real panelWidth: Math.max(Math.min(content.width * 0.4, Theme.px(420)),
                                                        root.lyingPhone ? Math.min(content.width * 0.5, 7 * Theme.touchSize + 40) : 280)

            x: content.gap
            y: root.stacked ? 0 : content.gap / 2
            width: root.stacked ? content.width - 2 * content.gap : content.width - panelWidth - 3 * content.gap
            height: root.stacked ? Math.min(width + 2 * rowHeight + barSpace,
                                            Math.max(content.height - content.panelMinimum,
                                                     Math.min(content.boardUsable + 2 * rowHeight, content.height - content.panelSmallest)))
                                 : content.height - content.gap
            // Loading a game needs the space for text and keyboard. The settings only show a board that is large enough.
            visible: !root.coversBoard && (!root.stacked || root.showsGame || (!["load", "friend", "friendSettings"].includes(root.view) && boardSize >= 200))
            dense: content.dense
            barMayLie: root.stacked
            compact: root.lyingPhone
            drawingMode: actions.draw.checked
            drawingColor: root.view === "friend" ? friendPage.drawingColor : analysisPage.drawingColor
            showsCoach: analysisPage.visible && analysisPage.showsCoach
            explainsBestMove: analysisPage.explainsBestMove
        }

        Rectangle {
            id: panel

            readonly property int inset: root.stacked || root.lyingPhone ? 8 : 16
            readonly property real below: board.visible ? board.height + content.gap : content.gap
            // Space for the notice below the pages. A small panel is covered instead, the board never.
            readonly property real reserved: loading.visible && height >= Theme.px(230) ? loading.height + 8 : 0
            // Space for the presentation above the pages, in every view
            readonly property real barSpace: presentationBar.visible ? presentationBar.implicitHeight + inset : 0

            x: root.stacked || !board.visible ? content.gap : board.x + board.width + content.gap
            y: root.stacked ? below : content.gap
            width: content.width - x - content.gap
            height: content.height - y - content.gap
            radius: 12
            color: Theme.panel

            AnalysisPage {
                id: analysisPage

                anchors { fill: parent; margins: panel.inset; topMargin: panel.inset + panel.barSpace; bottomMargin: anchors.margins + panel.reserved }
                visible: root.view === "analysis"
                commands: actions
                controlsAtBottom: root.stacked || root.lyingPhone
                // On a narrow window the navigation leads there and the space belongs to the moves.
                offersResults: GameLoader.fromSearch && !root.stacked
                drawingMode: actions.draw.checked
                tight: content.tight
                coversBoard: root.coversBoard
                onCoverRequested: root.wantsOverview = true
                onChoosingChanged: {
                    if (choosing || !root.choseMove)
                        return;
                    root.choseMove = false;
                    root.wantsOverview = false;
                }
                onBack: root.goBack()
            }
            LoadPage {
                id: loadPage

                anchors { fill: parent; topMargin: panel.barSpace; bottomMargin: panel.reserved }
                visible: root.view === "load"
                commands: actions
                canSave: dialogs.canSave
                canGoBack: root.stacked || root.lyingPhone
                stacked: root.stacked
                coveredTop: root.SafeArea.margins.top
                coveredBottom: Math.max(root.SafeArea.margins.bottom, root.keyboardHeight)
                onBack: root.goBack()
            }
            FriendPage {
                id: friendPage

                anchors { fill: parent; topMargin: panel.barSpace; bottomMargin: panel.reserved }
                visible: root.view === "friend"
                commands: actions
                canGoBack: root.stacked || root.lyingPhone
                controlsAtBottom: root.stacked || root.lyingPhone
                drawingMode: actions.draw.checked
                inset: panel.inset
                onBack: root.goBack()
                onLeaveRequested: actions.leaveRoom.trigger()
            }
            FriendSettingsPage {
                anchors { fill: parent; topMargin: panel.barSpace; bottomMargin: panel.reserved }
                visible: root.view === "friendSettings"
                canGoBack: true
                backText: qsTr("Zurück zu „Mit Freund“")
                onBack: root.goBack()
            }
            AppearancePage {
                id: appearancePage

                anchors { fill: parent; topMargin: panel.barSpace; bottomMargin: panel.reserved }
                visible: root.view === "appearance"
                canGoBack: root.stacked || root.lyingPhone
                canChooseFolder: dialogs.canChooseFolder
                onBack: root.goBack()
                onImportRequested: dialogs.importPieces()
                onResetRequested: {
                    Appearance.reset();
                    FriendGameArchive.reset();
                    importProblem = "";
                    if (root.desktop)
                        WindowPlacement.reset(root);
                }
            }
            AnalysisSettingsPage {
                anchors { fill: parent; topMargin: panel.barSpace; bottomMargin: panel.reserved }
                visible: root.view === "analysisSettings"
                canGoBack: true
                backText: qsTr("Zurück zur Analyse")
                commands: actions
                onBack: root.goBack()
            }
            // Only the desktop app contains this file.
            Loader {
                id: stockfishPage

                anchors { fill: parent; topMargin: panel.barSpace; bottomMargin: panel.reserved }
                active: root.view === "stockfish"
                onActiveChanged: if (active) setSource("stockfish/StockfishPage.qml", { commands: actions })
            }
            Connections {
                target: stockfishPage.item

                function onBack() {
                    root.goBack();
                }
            }
            // Who leads a presentation is always in view.
            PresentationBar {
                id: presentationBar

                x: panel.inset
                y: panel.inset
                width: parent.width - 2 * panel.inset
                height: implicitHeight
                commands: actions
            }
            LoadingNotice {
                id: loading

                anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 8 }
                visible: GameLoader.busy && !loadPage.showsInput
            }
        }
    }

    PreviewBoard {
        flipped: board.flipped
        z: 1
    }
    MessageBox {
        id: problem

        anchors { left: parent.left; right: parent.right; bottom: content.bottom; margins: 12 }
        visible: text
        onDismissed: text = ""
    }
    // Another Stockfish than the chosen one is used.
    MessageBox {
        anchors { left: parent.left; right: parent.right; bottom: problem.visible ? problem.top : content.bottom; margins: 12 }
        height: Math.min(implicitHeight, content.height / 2)
        visible: text && !GameAnalysis.locked
        text: AnalysisSettings.notice
        onDismissed: AnalysisSettings.dismissNotice()
    }
    DropTarget {
        anchors.fill: parent
        enabled: !actions.blocked
    }
}
