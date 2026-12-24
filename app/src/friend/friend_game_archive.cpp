// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/friend_game_archive.h"

#include "core/notation/pgn_reader.h"
#include "core/notation/pgn_writer.h"
#include "load/file_content.h"
#include "load/pgn_file_name.h"

#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>

namespace {

const auto kKey = QStringLiteral("friend/keepsGames");
constexpr int kMostAlike = 100; // games of the same players that began in the same minute

QString headerOf(const core::Game &game, const char *name)
{
    const std::string_view text = game.header(name);
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

bool contains(const QByteArray &file, const core::Game &game)
{
    const core::PgnContent content = core::readPgn(file.toStdString());
    return std::ranges::any_of(content.games, [&game](const core::Game &other) {
        return std::ranges::all_of(std::initializer_list<const char *>{"White", "Black", "Date", "Time"},
                                   [&](const char *name) { return other.header(name) == game.header(name); });
    });
}

} // namespace

FriendGameArchive::FriendGameArchive(QObject *parent)
    : QObject(parent),
      folder_(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/friend-games"))
{
}

bool FriendGameArchive::isAvailable() const
{
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS) || defined(Q_OS_WASM)
    return false;
#else
    return true;
#endif
}

bool FriendGameArchive::isDecided() const
{
    return !isAvailable() || QSettings().contains(kKey);
}

bool FriendGameArchive::isEnabled() const
{
    return isAvailable() && QSettings().value(kKey, false).toBool();
}

void FriendGameArchive::setEnabled(bool enabled)
{
    QSettings().setValue(kKey, enabled);
    emit changed();
}

void FriendGameArchive::reset()
{
    QSettings().remove(kKey);
    emit changed();
}

QString FriendGameArchive::folder() const
{
    return QDir::toNativeSeparators(folder_);
}

std::optional<GameFile> FriendGameArchive::add(const core::Game &game) const
{
    if (!QDir().mkpath(folder_))
        return std::nullopt;
    // For example 2026-12-24 18-30 Anna - Ben
    const QString title = QStringLiteral("%1 %2 %3 - %4")
                              .arg(headerOf(game, "Date").replace(u'.', u'-'), headerOf(game, "Time").left(5).replace(u':', u'-'),
                                   headerOf(game, "White"), headerOf(game, "Black"));
    const QByteArray content = QByteArray::fromStdString(core::writePgn(game));
    for (int number = 1; number <= kMostAlike; ++number) {
        const QString path = QDir(folder_).filePath(pgnFileName(number == 1 ? title : QStringLiteral("%1 %2").arg(title).arg(number)));
        const QUrl url = QUrl::fromLocalFile(path);
        if (QFileInfo::exists(path)) {
            // The app may have crashed right after writing it.
            const std::optional<QByteArray> known = readFile(url);
            if (known && contains(*known, game))
                return GameFile{url, fingerprintOf(*known)};
            continue;
        }
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size() || !file.commit())
            return std::nullopt;
        return GameFile{url, fingerprintOf(content)};
    }
    return std::nullopt;
}
