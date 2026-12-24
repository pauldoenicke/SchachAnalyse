// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/game_analysis.h"
#include "coach/coach_comment.h"
#include "core/evaluation/game_review.h"
#include "game/game_session.h"

#include <QObject>
#include <QQmlEngine>

#include <functional>

// Explains the move that led to the position on the board, and the whole game at its end.
//
// Only for finished games, and never while the analysis is locked for a game against a friend. Moves that the
// user tried out and plain positions get no comment.
class Coach : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(State state READ state NOTIFY changed FINAL)
    Q_PROPERTY(CoachComment comment READ comment NOTIFY changed FINAL)
    // Key moment and most frequent problems. Empty until every position is evaluated, or if nothing stands out.
    Q_PROPERTY(QString summary READ summary NOTIFY changed FINAL)
    // The same with its moves
    Q_PROPERTY(QList<CoachWord> summaryWords READ summaryWords NOTIFY changed FINAL)

public:
    enum State {
        Ready, // There is a comment.
        NotFinished, // open game or plain position
        Locked, // game against a friend
        NoMove, // start of the game
        TriedOut, // not a move of the game
        NotEvaluated, // The analysis has not come this far.
    };
    Q_ENUM(State)

    // The evaluations of the game that the analysis currently shows, one per position of the main line
    using Evaluations = std::function<core::Evaluations()>;

    // Session and analysis must outlive this object.
    Coach(const GameSession *session, const GameAnalysis *analysis, Evaluations evaluations, QObject *parent = nullptr);
    static Coach *create(QQmlEngine *engine, QJSEngine *);

    State state() const;
    CoachComment comment() const { return state() == Ready ? comment_ : CoachComment{}; }
    QString summary() const { return isAllowed() ? summary_ : QString(); }
    QList<CoachWord> summaryWords() const { return isAllowed() ? summaryWords_ : QList<CoachWord>(); }

signals:
    void changed();

protected:
    // The texts are finished sentences, so another language needs new ones.
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    bool isAllowed() const;
    void updateComment();
    void updateSummary();
    CoachComment commentFor(core::Game::NodeId id) const;

    const GameSession *const session_;
    const GameAnalysis *const analysis_;
    const Evaluations evaluations_;
    CoachComment comment_;
    int commentNode_ = -1; // The board may already show another position.
    QString summary_;
    QList<CoachWord> summaryWords_;
    // What everybody has been told about
    State shownState_ = NoMove;
    QString shownSummary_;
};
