// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/stored_seat.h"

#include "core/notation/pgn_reader.h"
#include "core/notation/pgn_writer.h"
#include "room/access/secret.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSettings>

namespace {

QByteArray write(const StoredSeat &seat)
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("secret"), QString::fromLatin1(seat.access.secret)},
        {QStringLiteral("token"), QString::fromLatin1(seat.access.token)},
        {QStringLiteral("host"), seat.isHost},
        {QStringLiteral("white"), seat.color == core::Color::White},
        {QStringLiteral("resigns"), seat.resigns},
        {QStringLiteral("game"), QString::fromStdString(core::writePgn(seat.game))},
    }).toJson(QJsonDocument::Compact);
}

std::optional<StoredSeat> read(const QByteArray &content)
{
    const QJsonObject object = QJsonDocument::fromJson(content).object();
    StoredSeat seat;
    seat.access.secret = object[u"secret"].toString().toLatin1();
    seat.access.token = object[u"token"].toString().toLatin1();
    seat.isHost = object[u"host"].toBool();
    seat.color = object[u"white"].toBool() ? core::Color::White : core::Color::Black;
    seat.resigns = object[u"resigns"].toBool(); // Older versions did not store it.
    if (!room::isSecret(seat.access.secret) || !room::isSecret(seat.access.token))
        return std::nullopt;
    core::PgnContent pgn = core::readPgn(object[u"game"].toString().toStdString());
    if (pgn.games.size() == 1)
        seat.game = std::move(pgn.games.front());
    return seat;
}

} // namespace

QString SeatStore::file() const
{
    return folder_ + QStringLiteral("/friend-game.json");
}

#ifdef Q_OS_WASM

static const auto kBrowserKey = QStringLiteral("friend/seat");

std::optional<StoredSeat> SeatStore::load() const
{
    return read(QSettings().value(kBrowserKey).toByteArray());
}

bool SeatStore::save(const StoredSeat &seat) const
{
    QSettings settings;
    settings.setValue(kBrowserKey, write(seat));
    settings.sync();
    return settings.status() == QSettings::NoError;
}

bool SeatStore::canSave() const
{
    return true; // The storage of a page is never full in practice, and trying it out would take long.
}

void SeatStore::remove() const
{
    QSettings().remove(kBrowserKey);
}

#else

std::optional<StoredSeat> SeatStore::load() const
{
    QFile file(this->file());
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;
    std::optional<StoredSeat> seat = read(file.readAll());
    // It is written at once, so nobody is still working on it.
    if (!seat)
        file.remove();
    return seat;
}

static bool replace(const QString &path, const QByteArray &content)
{
    QSaveFile file(path);
    // The rights come first, so that nobody else can open the file before it has any content.
    return file.open(QIODevice::WriteOnly) && file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        && file.write(content) == content.size() && file.commit();
}

bool SeatStore::save(const StoredSeat &seat) const
{
    return QDir().mkpath(folder_) && replace(file(), write(seat));
}

bool SeatStore::canSave() const
{
    // More than a game of several hundred moves
    constexpr qsizetype kEnough = 64 * 1024;
    const QString trial = file() + QStringLiteral(".trial");
    const bool succeeded = !QFileInfo(file()).isDir() && QDir().mkpath(folder_) && replace(trial, QByteArray(kEnough, ' '));
    QFile::remove(trial);
    return succeeded;
}

void SeatStore::remove() const
{
    QFile::remove(file());
}

#endif
