// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "tests/sources/test_server.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QTimeZone>

// Invented games in the form of the public API of Chess.com
struct FakeGame {
    qint64 id = 1000;
    QString white = QStringLiteral("TestPlayer");
    QString black = QStringLiteral("Opponent_1");
    QString whiteResult = QStringLiteral("win");
    QString blackResult = QStringLiteral("resigned");
    QDateTime end = QDateTime(QDate(2020, 5, 10), QTime(12, 0), QTimeZone::UTC);
    QString timeClass = QStringLiteral("blitz");
    QString timeControl = QStringLiteral("180+2");
    QString rules = QStringLiteral("chess");
    bool rated = true;
    QString pgn = {}; // empty: generated
    int whiteRating = 1500;
    int blackRating = 1400;
    double whiteAccuracy = 0; // 0: not analyzed
    double blackAccuracy = 0;

    QString uuid() const { return QStringLiteral("00000000-0000-11ee-8000-%1").arg(id, 12, 10, QChar(u'0')); }

    QString pgnText() const
    {
        if (!pgn.isEmpty())
            return pgn;
        const QString result = whiteResult == u"win" ? QStringLiteral("1-0")
            : blackResult == u"win"                  ? QStringLiteral("0-1")
                                                     : QStringLiteral("1/2-1/2");
        return QStringLiteral("[Event \"Live Chess\"]\n[Site \"Chess.com\"]\n[Date \"%1\"]\n[White \"%2\"]\n[Black \"%3\"]\n"
                              "[Result \"%4\"]\n[Link \"https://www.chess.com/game/live/%5\"]\n\n"
                              "1. e4 {[%clk 0:03:01.1]} 1... e5 {[%clk 0:03:00]} 2. Nf3 {[%clk 0:02:59]} %4\n")
            .arg(end.toString(u"yyyy.MM.dd"), white, black, result, uuid());
    }

    QJsonObject json() const
    {
        const QString kind = timeClass == u"daily" ? QStringLiteral("daily") : QStringLiteral("live");
        const auto player = [](const QString &name, int rating, const QString &result) {
            return QJsonObject{{"username", name}, {"rating", rating}, {"result", result},
                               {"@id", QStringLiteral("https://api.chess.com/pub/player/") + name.toLower()}};
        };
        QJsonObject game{{"url", QStringLiteral("https://www.chess.com/game/%1/%2").arg(kind).arg(id)},
                {"pgn", pgnText()},
                {"time_control", timeControl},
                {"end_time", end.toSecsSinceEpoch()},
                {"rated", rated},
                {"uuid", uuid()},
                {"time_class", timeClass},
                {"rules", rules},
                {"white", player(white, whiteRating, whiteResult)},
                {"black", player(black, blackRating, blackResult)}};
        if (whiteAccuracy > 0)
            game["accuracies"] = QJsonObject{{"white", whiteAccuracy}, {"black", blackAccuracy}};
        return game;
    }
};

// Answers like the servers of Chess.com. All games belong to the player "testplayer".
class FakeArchive
{
public:
    QMap<QString, QList<FakeGame>> months; // by "2020/05"
    QMap<QString, QJsonObject> liveInfo; // answers of the unofficial request, by ID
    QMap<QString, TestResponse> special; // by path, precedes everything else

    void add(const FakeGame &game) { months[game.end.toString(u"yyyy/MM")].append(game); }

    static QByteArray monthJson(const QList<FakeGame> &games)
    {
        QJsonArray array;
        for (const FakeGame &game : games)
            array.append(game.json());
        return QJsonDocument(QJsonObject{{"games", array}}).toJson(QJsonDocument::Compact);
    }

    TestResponse operator()(const TestRequest &request) const
    {
        if (special.contains(request.path))
            return special[request.path];
        const QString games = QStringLiteral("/pub/player/testplayer/games/");
        const QString info = QStringLiteral("/callback/live/game/");
        if (request.path == games + u"archives") {
            QJsonArray urls;
            for (const QString &month : months.keys())
                urls.append(QString(QStringLiteral("https://api.chess.com") + games + month));
            return {200, QJsonDocument(QJsonObject{{"archives", urls}}).toJson()};
        }
        if (request.path.startsWith(games) && months.contains(request.path.mid(games.size())))
            return {200, monthJson(months[request.path.mid(games.size())])};
        if (request.path.startsWith(info) && liveInfo.contains(request.path.mid(info.size())))
            return {200, QJsonDocument(QJsonObject{{"game", liveInfo[request.path.mid(info.size())]}}).toJson()};
        return {404, R"({"code":0,"message":"Not found."})"};
    }
};
