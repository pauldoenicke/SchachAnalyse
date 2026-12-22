// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/input/chesscom_link.h"

#include "sources/input/username.h"

#include <QRegularExpression>
#include <QStringList>
#include <QUrl>
#include <QUrlQuery>

namespace {

std::optional<GameLink::Kind> kindFromText(const QString &text)
{
    if (text == u"live")
        return GameLink::Kind::Live;
    if (text == u"daily")
        return GameLink::Kind::Daily;
    return std::nullopt;
}

std::optional<GameLink> gameFromPath(const QStringList &path)
{
    // Known forms, all of them also with something before or after:
    // game/live/<id>, game/daily/<id>, analysis/game/live/<id>, live/game/<id>, daily/game/<id>, game/<id>
    const qsizetype game = path.indexOf(u"game");
    if (game < 0)
        return std::nullopt;
    if (const auto kind = kindFromText(path.value(game + 1)); kind && isGameId(path.value(game + 2)))
        return GameLink{*kind, path[game + 2]};
    if (isGameId(path.value(game + 1))) {
        const auto kind = kindFromText(game > 0 ? path[game - 1] : QString());
        return GameLink{kind.value_or(GameLink::Kind::Live), path[game + 1]};
    }
    return std::nullopt;
}

QString usernameFromPath(const QStringList &path)
{
    for (const auto &[parent, child] : {std::pair(u"member", u""), std::pair(u"games", u"archive"),
                                        std::pair(u"pub", u"player")}) {
        const qsizetype index = path.indexOf(parent);
        if (index < 0)
            continue;
        const bool single = QStringView(child).isEmpty();
        if (!single && path.value(index + 1) != child)
            continue;
        const QString name = path.value(index + (single ? 1 : 2));
        if (isUsername(name))
            return name;
    }
    return {};
}

} // namespace

bool isGameId(const QString &text)
{
    static const QRegularExpression pattern(QStringLiteral(
        "\\A([0-9]{1,18}|[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12})\\z"));
    return pattern.match(text).hasMatch();
}

std::optional<ChessComLink> readChessComLink(const QString &text)
{
    const QUrl url(text.contains(u"://") ? text : QStringLiteral("https://") + text);
    const QString host = url.host();
    if ((url.scheme() != u"https" && url.scheme() != u"http")
        || (host != u"chess.com" && !host.endsWith(u".chess.com")))
        return std::nullopt;

    const QStringList path = url.path().toLower().split(u'/', Qt::SkipEmptyParts);
    std::optional<GameLink> game = gameFromPath(path);
    if (!game && path.contains(u"live")) {
        // Old links: https://www.chess.com/live#g=<id>
        const QString id = QUrlQuery(url.fragment()).queryItemValue(QStringLiteral("g"));
        if (isGameId(id))
            game = GameLink{GameLink::Kind::Live, id};
    }
    if (game) {
        const QString username = QUrlQuery(url).queryItemValue(QStringLiteral("username"));
        if (isUsername(username))
            game->username = username;
        return ChessComLink{.game = game};
    }
    if (const QString username = usernameFromPath(path); !username.isEmpty())
        return ChessComLink{.username = username};
    return std::nullopt;
}
