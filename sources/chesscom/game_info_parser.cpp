// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/chesscom/game_info_parser.h"

#include "sources/input/username.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTimeZone>

std::optional<GameInfo> parseGameInfo(const QByteArray &json)
{
    const QJsonObject game = QJsonDocument::fromJson(json).object()[u"game"].toObject();
    const QJsonValue finished = game[u"isFinished"];
    if (!finished.isBool())
        return std::nullopt;
    GameInfo info;
    info.finished = finished.toBool();
    if (!info.finished)
        return info;

    if (const QString type = game[u"type"].toString(); type != u"chess")
        info.variant = type.isEmpty() ? QStringLiteral("unknown") : type.left(30);
    info.endTime = QDateTime::fromSecsSinceEpoch(game[u"endTime"].toInteger(), QTimeZone::UTC);
    info.white = game[u"pgnHeaders"][u"White"].toString();
    info.black = game[u"pgnHeaders"][u"Black"].toString();
    if (info.endTime.toSecsSinceEpoch() <= 0 || (!isUsername(info.white) && !isUsername(info.black)))
        return std::nullopt;
    return info;
}
