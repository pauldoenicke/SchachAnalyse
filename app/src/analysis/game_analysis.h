// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/analysis_settings.h"
#include "analysis/analyzer_pool.h"
#include "analysis/move_evaluation_model.h"
#include "analysis/position_evaluation.h"
#include "game/game_session.h"

#include <QHash>
#include <QObject>
#include <QQmlEngine>

#include <vector>

// Analysis of the game in GameSession: all positions of the main line, and the position on the board, which
// may also be part of a variation or come from a FEN. The board always goes first.
//
// The results of the game depend neither on the device nor on what the user does in the meantime: their searches
// are always the same, and no other result is used for them.
//
// Only finished games get move classes and accuracy. All others only get evaluations and variations.
//
// In a presentation, results can come from the other app instead, see setShared(). Then this one searches only what
// is still its own part.
class GameAnalysis : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(State state READ state NOTIFY stateChanged FINAL)
    // German explanation, only for Failed and for the position on the board
    Q_PROPERTY(QString errorText READ errorText NOTIFY stateChanged FINAL)
    // False once it is certain that this device cannot run the engine. Then errorText says so for every game.
    Q_PROPERTY(bool possible READ isPossible NOTIFY stateChanged FINAL)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged FINAL)
    Q_PROPERTY(int positionCount READ positionCount NOTIFY progressChanged FINAL)
    Q_PROPERTY(int evaluatedCount READ evaluatedCount NOTIFY progressChanged FINAL)
    // Share of the engine that has been downloaded, from 0 to 1. -1 if nothing is being downloaded
    Q_PROPERTY(double download READ download NOTIFY downloadChanged FINAL)
    // The time that an analysis of this game takes in each level, judging by the last one on this device
    Q_PROPERTY(QList<int> expectedSeconds READ expectedSeconds NOTIFY expectedSecondsChanged FINAL)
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
    // The results of the game come from another app, see setShared().
    Q_PROPERTY(bool shared READ isSharedGame NOTIFY sharedChanged FINAL)

public:
    enum State { Idle, Running, Paused, Finished, Failed };
    Q_ENUM(State)
    // Same order as AnalysisLevel
    enum Level { Fast, Normal, Thorough };
    Q_ENUM(Level)

    // All must outlive this object.
    GameAnalysis(GameSession *session, AnalysisSettings *settings, AnalyzerPool *analyzers, QObject *parent = nullptr);
    static GameAnalysis *create(QQmlEngine *engine, QJSEngine *);

    State state() const { return state_; }
    QString errorText() const;
    bool isPossible() const { return possible_ || sharedGame_; }
    double progress() const { return static_cast<double>(evaluatedCount()) / positionCount(); }
    int positionCount() const { return moves_.rowCount(); }
    int evaluatedCount() const { return moves_.evaluatedCount(); }
    double download() const { return download_; }
    Level level() const { return level_; }
    void setLevel(Level level);
    bool isOutdated() const { return !sharedGame_ && (level_ != usedLevel_ || settings_->engine() != usedEngine_); }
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
    int expectedSeconds(Level level) const;
    QList<int> expectedSeconds() const { return {expectedSeconds(Fast), expectedSeconds(Normal), expectedSeconds(Thorough)}; }

    bool isLocked() const { return analyzers_->isLocked(); }
    // For games against a friend, where any help is forbidden. Ends all analysis immediately and hides its
    // results. Deliberately not available in QML.
    void setLocked(bool locked);

    // In a presentation. game: the results of the game come only from takeShared(), and the own ones are dropped.
    // board: the same for the other evaluations of the position on the board. Received results stay afterwards,
    // unless the game is incomplete, then this app begins its own analysis.
    void setShared(bool game, bool board);
    bool isSharedGame() const { return sharedGame_; }
    bool isSharedBoard() const { return sharedBoard_; }
    // A result of the other app. Ignored if this app finds it itself.
    void takeShared(core::Game::NodeId node, const Analysis &analysis, bool forGame);
    // The result that decides about classes and accuracy
    std::optional<Analysis> gameResult(core::Game::NodeId node) const;
    // The other evaluation of this position, with more variations or for moves tried out
    std::optional<Analysis> details(core::Game::NodeId node) const;

signals:
    void stateChanged();
    // For every result of the engine. Several results from the cache are announced together.
    void progressChanged();
    void downloadChanged();
    void expectedSecondsChanged();
    void levelChanged();
    void outdatedChanged();
    void followsBoardChanged();
    void lockedChanged();
    void gameChanged();
    void positionChanged();
    void sharedChanged();
    // This app has found a result, not another one.
    void resultFound(core::Game::NodeId node, bool forGame);

private:
    using NodeId = core::Game::NodeId;

    struct Search
    {
        NodeId node;
        int variations;
        bool forGame; // decides about classes and accuracy

        bool operator==(const Search &) const = default;
    };

    void reset();
    void resetIfReplaced();
    void adoptChoice();
    void abandonEngine();
    bool replaceBrokenEngine(const EngineError &error);
    void useRemembered();
    void finishProgress();
    int engineCount() const;
    SearchSettings settingsFor(const Search &search) const;
    void searchNext();
    void cancelSearches();
    std::vector<Search> nextSearches(int count) const;
    std::optional<Search> nextBoardSearch() const;
    std::optional<Analysis> knownWithoutEngine(const Search &search);
    const Analysis *known(NodeId id) const;
    void storeResult(const Search &search, const Analysis &analysis, bool own = true);
    bool knowsWholeGame() const;
    void updatePosition();
    void setPosition(const Analysis &analysis, bool complete);
    void setDownload(double share);
    void setState(State state, const QString &errorText = {});
    void handlePosition();
    void handleUpdate(const Analysis &analysis, int engine);
    void handleResult(const Analysis &analysis, int engine);
    void handleFailure(const EngineError &error, int engine);
    void measureSpeed();

    GameSession *const session_;
    AnalysisSettings *const settings_;
    AnalyzerPool *const analyzers_;
    const core::Game::Node *shownStart_ = nullptr; // tells games apart
    State state_ = Idle;
    QString errorText_;
    bool possible_ = true;
    Level level_ = Normal;
    // What the results come from
    Level usedLevel_ = Normal;
    QString usedEngine_;
    QString runningEngine_; // of AnalyzerPool. Differs from usedEngine_ if that one no longer exists.
    bool followsBoard_ = false;
    double download_ = -1;
    bool bundling_ = false; // progressChanged() has to wait
    bool progressPending_ = false;
    bool moreRemembered_ = false; // The time was up before all known results were taken over.
    bool sharedGame_ = false;
    bool sharedBoard_ = false;

    // Only from searches for the game
    QHash<NodeId, Analysis> results_;
    // Only for the board: moves that were tried out and more variations. The number is the one that was asked for.
    QHash<NodeId, std::pair<int, Analysis>> details_;
    std::vector<std::optional<Search>> searched_; // right now, by the number of the engine
    int lostEngines_ = 0; // since the last start
    double nodesPerSecond_; // of one engine
    std::optional<NodeId> failed_; // not tried again until the board shows another position
    PositionEvaluation position_;
    QString openingName_;
    QString openingCode_;
    MoveEvaluationModel moves_;
    core::GameAccuracy accuracy_;
};
