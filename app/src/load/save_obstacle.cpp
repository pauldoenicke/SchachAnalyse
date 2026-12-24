// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/save_obstacle.h"

#include "core/notation/pgn_comparison.h"
#include "core/notation/pgn_writer.h"

#include <QCoreApplication>
#include <QStringDecoder>

namespace {

bool isUtf8(const QByteArray &content)
{
    QStringDecoder decoder(QStringDecoder::Utf8);
    const QString text = decoder(content);
    return !decoder.hasError();
}

class SaveObstacle
{
    Q_DECLARE_TR_FUNCTIONS(SaveObstacle)

public:
    static QString of(const QString &name, const QByteArray &content, const LoadResult &loaded)
    {
        if (!name.endsWith(QStringLiteral(".pgn"), Qt::CaseInsensitive))
            return tr("„%1“ ist keine PGN-Datei und bleibt deshalb unverändert.").arg(name);
        if (loaded.games.size() + loaded.runningGames != 1)
            return tr("„%1“ enthält mehrere Partien. Beim Überschreiben gingen die anderen verloren.").arg(name);
        if (!isUtf8(content))
            return tr("„%1“ verwendet eine ältere Zeichenkodierung. Beim Überschreiben könnten Umlaute und fremde Schriftzeichen verloren gehen.").arg(name);
        if (!loaded.issues.empty())
            return tr("„%1“ war nicht vollständig lesbar. Beim Überschreiben ginge der Rest verloren.").arg(name);
        const std::string_view original(content.constData(), static_cast<std::size_t>(content.size()));
        if (!core::keepsEverything(original, core::writePgn(loaded.games.constFirst().game)))
            return tr("„%1“ enthält Angaben, die SchachAnalyse nicht speichern kann. Beim Überschreiben gingen sie verloren.").arg(name);
        return {};
    }
};

} // namespace

QString saveObstacle(const QString &fileName, const QByteArray &content, const LoadResult &loaded)
{
    return SaveObstacle::of(fileName, content, loaded);
}
