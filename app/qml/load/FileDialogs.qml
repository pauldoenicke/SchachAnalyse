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

    signal saved(problem: string)
    signal piecesImported(problem: string)

    function open() {
        openDialog.open();
    }

    // Into the file that the game comes from, otherwise the user chooses one.
    function save() {
        if (Qt.platform.os === "wasm") {
            GameSaver.download();
            saved("");
        } else if (GameSession.fileName) {
            saved(GameSaver.save(GameSession.file));
        } else {
            saveAs();
        }
    }

    function saveAs() {
        if (GameSession.fileName) {
            saveDialog.selectedFile = GameSession.file;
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
