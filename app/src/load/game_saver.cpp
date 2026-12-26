// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/game_saver.h"

#include "core/notation/pgn_writer.h"
#include "game/game_session.h"
#include "load/file_content.h"
#include "load/pgn_file_name.h"
#include "load/received_file_name.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QSaveFile>

#ifdef Q_OS_WASM
#include <QtGui/private/qwasmlocalfileaccess_p.h>
#endif

namespace {

// Phones hand out addresses that can only be written directly, without a temporary file next to them.
bool write(QFileDevice &file, const std::string &text)
{
    // Android opens an existing file without shortening it.
    return file.open(QIODevice::WriteOnly) && (file.resize(0) || file.size() == 0) && file.write(text.data(), static_cast<qint64>(text.size())) == static_cast<qint64>(text.size());
}

} // namespace

GameSaver::GameSaver(GameSession *session, QObject *parent) : QObject(parent), session_(session)
{
}

GameSaver *GameSaver::create(QQmlEngine *engine, QJSEngine *)
{
    return new GameSaver(engine->singletonInstance<GameSession *>("OwlMate", "GameSession"));
}

QString GameSaver::suggestedFileName() const
{
    const QString &received = session_->file().name;
    if (received.endsWith(QStringLiteral(".pgn"), Qt::CaseInsensitive))
        return received;
    return pgnFileName(session_->white().name + QStringLiteral(" - ") + session_->black().name);
}

QUrl GameSaver::file() const
{
    return session_->file().url;
}

QUrl GameSaver::suggestedFile() const
{
    if (session_->ownsFile() || file().isEmpty())
        return file();
    return QUrl::fromLocalFile(QFileInfo(file().toLocalFile()).dir().filePath(suggestedFileName()));
}

QString GameSaver::overwriteProblem() const
{
    const GameFile &file = session_->file();
    if (!file.obstacle.isEmpty())
        return file.obstacle;
    if (!QFileInfo::exists(file.url.toLocalFile()))
        return {};
    const std::optional<QByteArray> content = readFile(file.url);
    if (content && fingerprintOf(*content) == file.fingerprint)
        return {};
    return tr("„%1“ wurde inzwischen von einem anderen Programm oder in einem anderen Fenster geändert. Beim Überschreiben gingen diese Änderungen verloren.")
        .arg(session_->fileName());
}

QString GameSaver::save(const QUrl &url) const
{
    const std::string text = core::writePgn(session_->game());
    bool saved = false;
    if (url.isLocalFile()) {
        // An existing file stays intact if something goes wrong.
        QSaveFile file(url.toLocalFile());
        saved = write(file, text) && file.commit();
    } else {
        QFile file(url.toString());
        saved = write(file, text) && file.flush();
    }
    if (saved) {
        if (url.isLocalFile())
            session_->markSavedTo({url, fingerprintOf(QByteArray::fromStdString(text))});
        else // The address cannot be used again later.
            session_->markSavedTo({.name = receivedFileName(QFileInfo(url.toString()).fileName())});
    }
    return saved ? QString() : tr("Die Datei lässt sich nicht speichern. Prüfe den freien Speicher oder wähle einen anderen Ordner.");
}

void GameSaver::download() const
{
#ifdef Q_OS_WASM
    QWasmLocalFileAccess::saveFile(QByteArray::fromStdString(core::writePgn(session_->game())),
                                   suggestedFileName().toStdString());
    session_->markSaved();
#endif
}

void GameSaver::copy() const
{
    QGuiApplication::clipboard()->setText(QString::fromStdString(core::writePgn(session_->game())));
}
