// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/update/release.h"

#include "engine/uci/installed_engines.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVersionNumber>

namespace {

const auto kProject = QStringLiteral("https://github.com/official-stockfish/Stockfish");
const auto kTagStart = QStringLiteral("sf_");

QByteArray sha256From(const QString &digest)
{
    const auto start = QStringLiteral("sha256:");
    const QByteArray sum = digest.startsWith(start) ? QByteArray::fromHex(digest.sliced(start.size()).toLatin1()) : QByteArray();
    // fromHex() skips whatever is not a digit.
    return sum.size() == 32 && digest.size() == start.size() + 64 ? sum : QByteArray();
}

} // namespace

QString releaseFileName()
{
#if defined(Q_OS_MACOS)
    return QStringLiteral("stockfish-macos-universal");
#else
#if defined(Q_OS_WIN)
    const QString system = QStringLiteral("windows");
#else
    const QString system = QStringLiteral("linux");
#endif
#if defined(Q_PROCESSOR_ARM_64)
    const QString processor = QStringLiteral("arm64");
#else
    const QString processor = QStringLiteral("x86-64");
#endif
    return QStringLiteral("stockfish-%1-%2-universal").arg(system, processor);
#endif
}

QString releaseFileExtension()
{
#ifdef Q_OS_WIN
    return QStringLiteral(".zip");
#else
    return QStringLiteral(".tar.gz");
#endif
}

std::optional<Release> newestRelease(const QByteArray &json, const QString &file)
{
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isArray())
        return std::nullopt;
    std::optional<Release> newest;
    for (const QJsonValue &value : document.array()) {
        const QJsonObject entry = value.toObject();
        const QString tag = entry.value(u"tag_name").toString();
        const QString version = tag.startsWith(kTagStart) ? tag.sliced(kTagStart.size()) : QString();
        // Whoever does not say so clearly is treated as a preview.
        if (!isEngineVersion(version) || entry.value(u"prerelease").toBool(true) || entry.value(u"draft").toBool(true))
            continue;
        if (newest && !isNewer(version, newest->version))
            continue;
        newest = Release{version};
        for (const QJsonValue &asset : entry.value(u"assets").toArray()) {
            if (asset[u"name"].toString() == file) {
                newest->size = qMax<qint64>(0, asset[u"size"].toInteger());
                newest->sha256 = sha256From(asset[u"digest"].toString());
            }
        }
    }
    return newest;
}

bool isNewer(const QString &version, const QString &than)
{
    return QVersionNumber::fromString(version) > QVersionNumber::fromString(than);
}

QUrl releaseNotes(const QString &version)
{
    return QUrl(kProject + QStringLiteral("/releases/tag/") + kTagStart + version);
}

QUrl releaseSource(const QString &version)
{
    return QUrl(kProject + QStringLiteral("/tree/") + kTagStart + version);
}

QUrl releaseLicense(const QString &version)
{
    return QUrl(kProject + QStringLiteral("/blob/") + kTagStart + version + QStringLiteral("/Copying.txt"));
}
