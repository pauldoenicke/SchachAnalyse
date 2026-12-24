// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs

// Dialogs of the system for choosing files
Item {
    id: root

    // Phones and browsers do not hand out folders, there the twelve images are chosen one by one.
    readonly property bool canChooseFolder: !["android", "ios", "wasm"].includes(Qt.platform.os)
    // The file picker of iOS can only open files.
    readonly property bool canSave: Qt.platform.os !== "ios"

    // While the user chooses a file, the game must stay the one that is meant.
    readonly property bool choosing: openDialog.visible || saveDialog.visible

    signal saved(problem: string)
    // Saving would destroy something. overwrite() or saveAs() goes on.
    signal overwriteQuestioned(reason: string)
    signal piecesImported(problem: string)

    function open() {
        openDialog.open();
    }

    // Into the file that the game comes from if nothing is lost there, otherwise the user decides.
    function save() {
        if (Qt.platform.os === "wasm") {
            GameSaver.download();
            saved("");
        } else if (!GameSession.fileName) {
            saveAs();
        } else if (GameSaver.overwriteProblem()) {
            overwriteQuestioned(GameSaver.overwriteProblem());
        } else {
            overwrite();
        }
    }

    function overwrite() {
        saved(GameSaver.overwrite());
    }

    function saveAs() {
        if (GameSession.fileName) {
            saveDialog.selectedFile = GameSaver.suggestedFile();
            saveDialog.open();
            return;
        }
        const folder = saveDialog.currentFolder.toString();
        saveDialog.selectedFile = (folder ? folder + "/" : "") + encodeURIComponent(GameSaver.suggestedFileName());
        saveDialog.open();
    }

    function importPieces() {
        if (canChooseFolder)
            pieceFolder.open();
        else
            pieceFiles.open();
    }

    Connections {
        target: GameSession

        // The dialog was about another game.
        function onGameChanged() {
            saveDialog.close();
        }
    }
    FileDialog {
        id: openDialog

        title: qsTr("PGN öffnen")
        nameFilters: [qsTr("Schachpartien (*.pgn *.txt *.fen)"), qsTr("Alle Dateien (*)")]
        onAccepted: GameLoader.loadFile(selectedFile)
    }
    FileDialog {
        id: saveDialog

        title: qsTr("Als PGN speichern")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "pgn"
        nameFilters: [qsTr("Schachpartien (*.pgn)")]
        onAccepted: root.saved(GameSaver.save(selectedFile))
    }
    FolderDialog {
        id: pieceFolder

        title: qsTr("Ordner mit zwölf Figuren wählen")
        onAccepted: root.piecesImported(PieceSets.importFolder(selectedFolder))
    }
    FileDialog {
        id: pieceFiles

        title: qsTr("Zwölf Figuren wählen")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Bilder (*.svg *.png)")]
        onAccepted: root.piecesImported(PieceSets.importFiles(selectedFiles))
    }
}
