// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QUrl>
#include <QUuid>

#include <optional>

// A finished game in the archive of a player. The enums are flags, so that filters can combine them.
struct GameSummary {
    Q_GADGET

public:
    enum Color { White = 1, Black = 2 };
    Q_ENUM(Color)

    // Aborted games have ended without a result, for example because the tournament was over.
    enum Outcome { Win = 1, Draw = 2, Loss = 4, Aborted = 8 };
    Q_ENUM(Outcome)

    enum TimeClass { UnknownTimeClass = 1, Bullet = 2, Blitz = 4, Rapid = 8, Daily = 16 };
    Q_ENUM(TimeClass)

    enum Rating { Rated = 1, Casual = 2 };
    Q_ENUM(Rating)

    enum Reason {
        UnknownReason,
        Checkmate,
        Resignation,
        Timeout,
        Abandonment,
        Agreement,
        Repetition,
        Stalemate,
        InsufficientMaterial,
        FiftyMoves,
        TimeoutVsInsufficientMaterial,
        VariantRule, // for example three checks
    };
    Q_ENUM(Reason)

    struct Player {
        QString name;
        int rating = 0; // 0 if unknown
        std::optional<double> accuracy; // calculated by Chess.com, in percent
    };

    struct TimeControl {
        int baseSeconds = 0;
        int incrementSeconds = 0;
        int secondsPerMove = 0; // only daily games
    };

    const Player &player() const { return color == White ? white : black; }
    const Player &opponent() const { return color == White ? black : white; }
    bool isStandardChess() const { return variant.isEmpty(); }

    Player white;
    Player black;
    Color color = White; // of the player whose archive this is
    Outcome outcome = Draw; // from the point of view of that player
    Reason reason = UnknownReason;
    TimeClass timeClass = UnknownTimeClass;
    TimeControl timeControl;
    bool rated = false;
    QDateTime endTime;
    // A long history has tens of thousands of games, so everything that is not shown stays out of here.
    QUrl link() const
    {
        const QString kind = timeClass == Daily ? QStringLiteral("daily") : QStringLiteral("live");
        return QUrl(QStringLiteral("https://www.chess.com/game/%1/%2").arg(kind).arg(id));
    }

    QString variant; // empty for standard chess, otherwise the name used by Chess.com, for example "chess960"
    qint64 id = 0; // number at the end of the link
    QUuid uuid;
};
