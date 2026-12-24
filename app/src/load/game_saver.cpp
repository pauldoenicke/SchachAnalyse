// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/game_saver.h"

#include "core/notation/pgn_writer.h"
#include "game/game_session.h"

#include <QClipboard>
#include <QFile>
#include <QGuiApplication>
#include <QRegularExpression>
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
    return new GameSaver(engine->singletonInstance<GameSession *>("SchachAnalyse", "GameSession"));
}

QString GameSaver::suggestedFileName() const
{
    static const QRegularExpression unsafe(QStringLiteral(R"([^\w -]+)"), QRegularExpression::UseUnicodePropertiesOption);
    QString name = session_->white().name + QStringLiteral(" - ") + session_->black().name;
    return name.remove(unsafe).left(80).trimmed() + QStringLiteral(".pgn");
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
        session_->markSaved();
        session_->setFile(url.isLocalFile() ? url : QUrl());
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
