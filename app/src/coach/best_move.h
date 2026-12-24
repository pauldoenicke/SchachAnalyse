// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/game_analysis.h"
#include "coach/move_links.h"

#include <QObject>
#include <QQmlEngine>

// The move that the arrow on the board stands for. After a move of the game that had a better alternative, that is
// the move which should have been played instead. In every other position it is the best way to go on.
class BestMove : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // Choice of the user, stored immediately
    Q_PROPERTY(bool shown READ isShown WRITE setShown NOTIFY shownChanged FINAL)
    // Shown, and there is such a move
    Q_PROPERTY(bool active READ isActive NOTIFY changed FINAL)
    Q_PROPERTY(Kind kind READ kind NOTIFY changed FINAL)
    Q_PROPERTY(int from READ from NOTIFY changed FINAL)
    Q_PROPERTY(int to READ to NOTIFY changed FINAL)
    // Says the same as the arrow: Besser war Sf3
    Q_PROPERTY(QString text READ text NOTIFY changed FINAL)
    Q_PROPERTY(QList<CoachWord> words READ words NOTIFY changed FINAL)
    // To the position after the move, for GameSession.follow()
    Q_PROPERTY(MovePath path READ path NOTIFY changed FINAL)

public:
    enum Kind {
        None, // not evaluated, or the game is over in this position
        Continuation, // from the position on the board
        Instead, // from the position before it
    };
    Q_ENUM(Kind)

    // Both must outlive this object.
    BestMove(const GameSession *session, GameAnalysis *analysis, QObject *parent = nullptr);
    static BestMove *create(QQmlEngine *engine, QJSEngine *);

    bool isShown() const { return shown_; }
    void setShown(bool shown);
    bool isActive() const { return shown_ && move_.kind != None; }
    Kind kind() const { return move_.kind; }
    int from() const { return move_.from; }
    int to() const { return move_.to; }
    QString text() const { return move_.text; }
    QList<CoachWord> words() const { return move_.words; }
    MovePath path() const { return move_.path; }

signals:
    void shownChanged();
    void changed();

private:
    struct Move
    {
        Kind kind = None;
        int from = -1;
        int to = -1;
        QString text = {};
        QList<CoachWord> words = {};
        MovePath path = {};

        bool operator==(const Move &) const = default;
    };

    void update();
    Move find() const;
    // line: moves of the engine that begin at the node
    Move describe(Kind kind, int node, const QStringList &line) const;

    const GameSession *const session_;
    GameAnalysis *const analysis_;
    bool shown_;
    Move move_;
};
