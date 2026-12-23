// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/analysis_settings.h"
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
    Q_PROPERTY(int positionCount READ positionCount NOTIFY progressChanged FINAL)
    Q_PROPERTY(int evaluatedCount READ evaluatedCount NOTIFY progressChanged FINAL)
    // Share of the engine that has been downloaded, from 0 to 1. -1 if nothing is being downloaded
    Q_PROPERTY(double download READ download NOTIFY downloadChanged FINAL)
    Q_PROPERTY(Level level READ level WRITE setLevel NOTIFY levelChanged FINAL)
    // Level or engine have been changed, but the results are still those from before. start() replaces them.
    Q_PROPERTY(bool outdated READ isOutdated NOTIFY outdatedChanged FINAL)
    // Whether the position on the board is always evaluated, with as many variations as the settings say.
    // Otherwise that only happens during and after an analysis of the game.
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

    // All must outlive this object.
    GameAnalysis(GameSession *session, AnalysisSettings *settings, PositionAnalyzer *analyzer, QObject *parent = nullptr);
    static GameAnalysis *create(QQmlEngine *engine, QJSEngine *);

    State state() const { return state_; }
    QString errorText() const { return errorText_; }
    double progress() const { return static_cast<double>(evaluatedCount()) / positionCount(); }
    int positionCount() const { return moves_.rowCount(); }
    int evaluatedCount() const { return moves_.evaluatedCount(); }
    double download() const { return download_; }
    Level level() const { return level_; }
    void setLevel(Level level);
    bool isOutdated() const { return level_ != usedLevel_ || settings_->engine() != usedEngine_; }
    bool followsBoard() const { return followsBoard_; }
    void setFollowsBoard(bool follows);
    bool isRated() const { return session_->game().isFinished(); }
    PositionEvaluation position() const { return position_; }
    QString openingName() const { return openingName_; }
    QString openingCode() const { return openingCode_; }
    MoveEvaluationModel *moves() { return &moves_; }
    double whiteAccuracy() const { return accuracy_.white.value_or(-1); }
    double blackAccuracy() const { return accuracy_.black.value_or(-1); }

    // Analyzes the game, or continues after pause() or a failure. Begins again if the results are outdated.
    Q_INVOKABLE void start();
    // What has been evaluated so far stays.
    Q_INVOKABLE void pause();
    // After an error, for the game or only for the position on the board.
    Q_INVOKABLE void retry();
    // The time that an analysis of this game takes at most
    Q_INVOKABLE int longestSeconds(Level level) const;

    bool isLocked() const { return analyzer_->isLocked(); }
    // For games against a friend, where any help is forbidden. Ends all analysis immediately and hides its
    // results. Deliberately not available in QML.
    void setLocked(bool locked);

signals:
    void stateChanged();
    // For every result of the engine. Several results from the cache are announced together.
    void progressChanged();
    void downloadChanged();
    void levelChanged();
    void outdatedChanged();
    void followsBoardChanged();
    void lockedChanged();
    void gameChanged();
    void positionChanged();

private:
    using NodeId = core::Game::NodeId;

    struct Search
    {
        NodeId node;
        int variations;

        bool operator==(const Search &) const = default;
    };

    void reset();
    void resetIfReplaced();
    void adoptChoice();
    void useRemembered();
    void announceProgress();
    void finishProgress();
    SearchSettings settingsFor(const Search &search) const;
    void searchNext();
    std::optional<Search> nextSearch() const;
    std::optional<Analysis> knownWithoutEngine(const Search &search);
    bool hasEnoughLines(NodeId id) const;
    const Analysis *known(NodeId id) const;
    void store(NodeId id, const Analysis &analysis);
    void storeResult(const Search &search, const Analysis &analysis);
    void updatePosition();
    void setPosition(const Analysis &analysis, bool complete);
    void setDownload(double share);
    void setState(State state, const QString &errorText = {});
    void handlePosition();
    void handleUpdate(const Analysis &analysis);
    void handleResult(const Analysis &analysis);
    void handleFailure(const EngineError &error);

    GameSession *const session_;
    AnalysisSettings *const settings_;
    PositionAnalyzer *const analyzer_;
    const core::Game::Node *shownStart_ = nullptr; // tells games apart
    State state_ = Idle;
    QString errorText_;
    Level level_ = Normal;
    // What the results come from
    Level usedLevel_ = Normal;
    QString usedEngine_;
    bool followsBoard_ = false;
    double download_ = -1;
    bool bundling_ = false; // progressChanged() has to wait
    bool progressPending_ = false;

    // Always with the same number of variations, so that the classes do not depend on what was on the board.
    QHash<NodeId, Analysis> results_;
    // With more variations, only for the board. The number is the one that was asked for.
    QHash<NodeId, std::pair<int, Analysis>> details_;
    std::optional<Search> searched_; // with the engine right now
    std::optional<NodeId> failed_; // not tried again until the board shows another position
    PositionEvaluation position_;
    QString openingName_;
    QString openingCode_;
    MoveEvaluationModel moves_;
    core::GameAccuracy accuracy_;
};
