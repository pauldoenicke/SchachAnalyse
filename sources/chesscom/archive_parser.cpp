// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/chesscom/archive_parser.h"

#include "sources/input/chesscom_link.h"
#include "sources/input/username.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTimeZone>

#include <algorithm>
#include <functional>

namespace {

using Reason = GameSummary::Reason;

// The result codes of https://www.chess.com/news/view/published-data-api except "win". It does not
// mention "aborted".
const QHash<QString, Reason> &lossCodes()
{
    static const QHash<QString, Reason> codes{
        {QStringLiteral("checkmated"), Reason::Checkmate},
        {QStringLiteral("timeout"), Reason::Timeout},
        {QStringLiteral("resigned"), Reason::Resignation},
        {QStringLiteral("abandoned"), Reason::Abandonment},
        {QStringLiteral("lose"), Reason::UnknownReason},
        {QStringLiteral("kingofthehill"), Reason::VariantRule},
        {QStringLiteral("threecheck"), Reason::VariantRule},
        {QStringLiteral("bughousepartnerlose"), Reason::VariantRule},
    };
    return codes;
}

const QHash<QString, Reason> &drawCodes()
{
    static const QHash<QString, Reason> codes{
        {QStringLiteral("agreed"), Reason::Agreement},
        {QStringLiteral("repetition"), Reason::Repetition},
        {QStringLiteral("stalemate"), Reason::Stalemate},
        {QStringLiteral("insufficient"), Reason::InsufficientMaterial},
        {QStringLiteral("50move"), Reason::FiftyMoves},
        {QStringLiteral("timevsinsufficient"), Reason::TimeoutVsInsufficientMaterial},
    };
    return codes;
}

GameSummary::TimeClass timeClassFrom(const QString &text)
{
    static const QHash<QString, GameSummary::TimeClass> classes{
        {QStringLiteral("bullet"), GameSummary::Bullet},
        {QStringLiteral("blitz"), GameSummary::Blitz},
        {QStringLiteral("rapid"), GameSummary::Rapid},
        {QStringLiteral("daily"), GameSummary::Daily},
    };
    return classes.value(text, GameSummary::UnknownTimeClass);
}

// "180", "180+2" or "1/259200" for one move in three days
GameSummary::TimeControl timeControlFrom(const QString &text)
{
    static const QRegularExpression pattern(
        QStringLiteral("\\A(?:1/(?<perMove>[0-9]{1,8})|(?<base>[0-9]{1,8})(?:\\+(?<increment>[0-9]{1,8}))?)\\z"));
    const QRegularExpressionMatch match = pattern.match(text);
    return {match.captured(u"base").toInt(), match.captured(u"increment").toInt(), match.captured(u"perMove").toInt()};
}

GameSummary::Player playerFrom(const QJsonObject &json, const QJsonValue &accuracy)
{
    GameSummary::Player player{json[u"username"].toString(), std::clamp(json[u"rating"].toInt(), 0, 9999), {}};
    if (const double value = accuracy.toDouble(-1); value >= 0 && value <= 100)
        player.accuracy = value;
    return player;
}

// Nothing if the address does not lead to a game on Chess.com
std::optional<GameLink> gameLinkFrom(const QString &address)
{
    const std::optional<ChessComLink> link = readChessComLink(address);
    return link && link->game && !link->game->hasUuid() ? link->game : std::nullopt;
}

std::optional<ArchivedGame> gameFrom(const QJsonObject &json, const QString &player)
{
    const QJsonObject accuracies = json[u"accuracies"].toObject();
    GameSummary game;
    game.white = playerFrom(json[u"white"].toObject(), accuracies[u"white"]);
    game.black = playerFrom(json[u"black"].toObject(), accuracies[u"black"]);
    const std::optional<GameLink> link = gameLinkFrom(json[u"url"].toString());
    const qint64 endTime = json[u"end_time"].toInteger();
    if (!isUsername(game.white.name) || !isUsername(game.black.name) || !link || endTime <= 0)
        return std::nullopt;
    if (game.white.name.compare(player, Qt::CaseInsensitive) == 0)
        game.color = GameSummary::White;
    else if (game.black.name.compare(player, Qt::CaseInsensitive) == 0)
        game.color = GameSummary::Black;
    else
        return std::nullopt;

    const QString white = json[u"white"][u"result"].toString();
    const QString black = json[u"black"][u"result"].toString();
    if ((white == u"win") != (black == u"win")) {
        const bool won = (white == u"win") == (game.color == GameSummary::White);
        game.outcome = won ? GameSummary::Win : GameSummary::Loss;
        game.reason = lossCodes().value(white == u"win" ? black : white, Reason::UnknownReason);
    } else if (drawCodes().contains(white) || drawCodes().contains(black)) {
        game.outcome = GameSummary::Draw;
        game.reason = drawCodes().value(drawCodes().contains(white) ? white : black);
    } else if (white == u"aborted" && black == u"aborted") {
        game.outcome = GameSummary::Aborted;
    } else {
        return std::nullopt;
    }

    game.timeClass = timeClassFrom(json[u"time_class"].toString());
    // The link decides, because both kinds count their games separately.
    if (link->kind == GameLink::Kind::Daily)
        game.timeClass = GameSummary::Daily;
    else if (game.timeClass == GameSummary::Daily)
        game.timeClass = GameSummary::UnknownTimeClass;
    game.timeControl = timeControlFrom(json[u"time_control"].toString());
    game.rated = json[u"rated"].toBool();
    game.endTime = QDateTime::fromSecsSinceEpoch(endTime, QTimeZone::UTC);
    // Without the name of the rules nobody knows whether it is standard chess.
    if (const QString rules = json[u"rules"].toString(QStringLiteral("unknown")); rules != u"chess")
        game.variant = rules.left(30);
    game.id = link->id.toLongLong();
    game.uuid = QUuid::fromString(json[u"uuid"].toString());
    return ArchivedGame{game, json[u"pgn"].toString().toUtf8()};
}

} // namespace

std::optional<ArchiveList> parseArchiveList(const QByteArray &json, const QString &requestedPlayer)
{
    const QJsonValue archives = QJsonDocument::fromJson(json).object()[u"archives"];
    if (!archives.isArray())
        return std::nullopt;
    static const QRegularExpression pattern(
        QStringLiteral("/player/(?<player>[^/]+)/games/(?<year>[0-9]{4})/(?<month>[0-9]{2})\\z"));
    ArchiveList list{requestedPlayer, {}};
    for (const QJsonValue &value : archives.toArray()) {
        const QRegularExpressionMatch match = pattern.match(value.toString());
        const ArchiveMonth month{match.captured(u"year").toInt(), match.captured(u"month").toInt()};
        if (!isUsername(match.captured(u"player")) || !month.firstDay().isValid())
            return std::nullopt;
        list.player = match.captured(u"player");
        list.months.append(month);
    }
    std::sort(list.months.begin(), list.months.end(), std::greater());
    list.months.erase(std::unique(list.months.begin(), list.months.end()), list.months.end());
    return list;
}

std::optional<MonthGames> parseMonth(const QByteArray &json, const QString &player)
{
    const QJsonValue games = QJsonDocument::fromJson(json).object()[u"games"];
    if (!games.isArray())
        return std::nullopt;
    MonthGames result;
    for (const QJsonValue &value : games.toArray()) {
        if (std::optional<ArchivedGame> game = gameFrom(value.toObject(), player))
            result.games.append(*std::move(game));
        else
            ++result.unreadable;
    }
    std::stable_sort(result.games.begin(), result.games.end(),
                     [](const ArchivedGame &a, const ArchivedGame &b) { return a.summary.endTime > b.summary.endTime; });
    return result;
}

std::optional<bool> parseIsClosed(const QByteArray &json)
{
    // For example "premium", "closed" or "closed:fair_play_violations"
    const QJsonValue status = QJsonDocument::fromJson(json).object()[u"status"];
    if (!status.isString())
        return std::nullopt;
    return status.toString().startsWith(u"closed");
}
