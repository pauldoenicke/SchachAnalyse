// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/move_evaluation_model.h"
#include "analysis/position_analyzer.h"
#include "analysis/position_evaluation.h"
#include "game/game_session.h"

#include <QHash>
#include <QObject>
#include <QQmlEngine>

// Analysis of the game in GameSession: all positions of the main line, and the position on the board, which
// may also be part of a variation or come from a FEN. The board always goes first.
//
// Only finished games get move classes and accuracy. All others only get evaluations and variations.
class GameAnalysis : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(State state READ state NOTIFY stateChanged FINAL)
    // German explanation, only for Failed and for the position on the board
    Q_PROPERTY(QString errorText READ errorText NOTIFY stateChanged FINAL)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged FINAL)
    Q_PROPERTY(Level level READ level WRITE setLevel NOTIFY levelChanged FINAL)
    // Whether the position on the board is evaluated even if the game is not being analyzed
    Q_PROPERTY(bool followsBoard READ followsBoard WRITE setFollowsBoard NOTIFY followsBoardChanged FINAL)
    Q_PROPERTY(bool locked READ isLocked NOTIFY lockedChanged FINAL)
    Q_PROPERTY(bool rated READ isRated NOTIFY gameChanged FINAL)
    Q_PROPERTY(PositionEvaluation position READ position NOTIFY positionChanged FINAL)
    Q_PROPERTY(QString openingName READ openingName NOTIFY positionChanged FINAL)
    Q_PROPERTY(QString openingCode READ openingCode NOTIFY positionChanged FINAL)
    Q_PROPERTY(MoveEvaluationModel *moves READ moves CONSTANT FINAL)
    // From 0 to 100, -1 until the analysis is complete
    Q_PROPERTY(double whiteAccuracy READ whiteAccuracy NOTIFY progressChanged FINAL)
    Q_PROPERTY(double blackAccuracy READ blackAccuracy NOTIFY progressChanged FINAL)

public:
    enum State { Idle, Running, Paused, Finished, Failed };
    Q_ENUM(State)
    // Same order as AnalysisLevel
    enum Level { Fast, Normal, Thorough };
    Q_ENUM(Level)

    // Both must outlive this object.
    GameAnalysis(GameSession *session, PositionAnalyzer *analyzer, QObject *parent = nullptr);
    static GameAnalysis *create(QQmlEngine *engine, QJSEngine *);

    State state() const { return state_; }
    QString errorText() const { return errorText_; }
    double progress() const;
    Level level() const { return level_; }
    void setLevel(Level level);
    bool followsBoard() const { return followsBoard_; }
    void setFollowsBoard(bool follows);
    bool isRated() const { return session_->game().isFinished(); }
    PositionEvaluation position() const { return position_; }
    QString openingName() const { return openingName_; }
    QString openingCode() const { return openingCode_; }
    MoveEvaluationModel *moves() { return &moves_; }
    double whiteAccuracy() const { return accuracy_.white.value_or(-1); }
    double blackAccuracy() const { return accuracy_.black.value_or(-1); }

    // Analyzes the game, or continues after pause() or a failure.
    Q_INVOKABLE void start();
    // What has been evaluated so far stays.
    Q_INVOKABLE void pause();

    bool isLocked() const { return analyzer_->isLocked(); }
    // For games against a friend, where any help is forbidden. Ends all analysis immediately and hides its
    // results. Deliberately not available in QML.
    void setLocked(bool locked);

signals:
    void stateChanged();
    void progressChanged();
    void levelChanged();
    void followsBoardChanged();
    void lockedChanged();
    void gameChanged();
    void positionChanged();

private:
    using NodeId = core::Game::NodeId;

    void reset();
    void resetIfReplaced();
    void searchNext();
    std::optional<NodeId> nextNode() const;
    void store(NodeId id, const Analysis &analysis);
    void updatePosition();
    void setState(State state, const QString &errorText = {});
    void handlePosition();
    void handleUpdate(const Analysis &analysis);
    void handleResult(const Analysis &analysis);
    void handleFailure(const EngineError &error);

    GameSession *const session_;
    PositionAnalyzer *const analyzer_;
    const core::Game::Node *shownStart_ = nullptr; // tells games apart
    State state_ = Idle;
    QString errorText_;
    Level level_ = Normal;
    bool followsBoard_ = false;

    QHash<NodeId, Analysis> results_;
    std::optional<NodeId> searched_; // with the engine right now
    std::optional<NodeId> failed_; // not tried again until the board shows another position
    PositionEvaluation position_;
    QString openingName_;
    QString openingCode_;
    MoveEvaluationModel moves_;
    core::GameAccuracy accuracy_;
};
