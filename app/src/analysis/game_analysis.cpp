// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/game_analysis.h"

#include "analysis/engine_error_text.h"
#include "analysis/engine_result.h"
#include "engine/create_engine.h"

#include <QSettings>
#include <QStandardPaths>

#include <algorithm>

namespace {

const auto kLevelKey = QStringLiteral("analysis/level");
constexpr qint64 kCacheBytes = 8 * 1024 * 1024; // some hundred games

QString cacheFile()
{
#ifdef Q_OS_WASM
    return {}; // Files do not outlive the page there.
#else
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/analysis.cache");
#endif
}

} // namespace

GameAnalysis *GameAnalysis::create(QQmlEngine *engine, QJSEngine *)
{
    auto *session = engine->singletonInstance<GameSession *>("SchachAnalyse", "GameSession");
    auto *analyzer = new PositionAnalyzer([] { return createEngine(); }, AnalysisCache(cacheFile(), kCacheBytes));
    auto *analysis = new GameAnalysis(session, analyzer);
    analyzer->setParent(analysis);
    return analysis;
}

GameAnalysis::GameAnalysis(GameSession *session, PositionAnalyzer *analyzer, QObject *parent)
    : QObject(parent), session_(session), analyzer_(analyzer)
{
    level_ = static_cast<Level>(std::clamp<int>(QSettings().value(kLevelKey, Normal).toInt(), Fast, Thorough));

    connect(session_, &GameSession::gameChanged, this, [this] {
        resetIfReplaced();
        emit gameChanged();
    });
    // Queued, because a new game first reports its position and only then gameChanged(). Until then, the
    // results still belong to the old game.
    connect(session_, &GameSession::positionChanged, this, &GameAnalysis::handlePosition, Qt::QueuedConnection);
    connect(analyzer_, &PositionAnalyzer::updated, this, &GameAnalysis::handleUpdate);
    connect(analyzer_, &PositionAnalyzer::finished, this, &GameAnalysis::handleResult);
    connect(analyzer_, &PositionAnalyzer::failed, this, &GameAnalysis::handleFailure);
    reset();
}

double GameAnalysis::progress() const
{
    return static_cast<double>(moves_.evaluatedCount()) / moves_.rowCount();
}

void GameAnalysis::setLevel(Level level)
{
    if (level == level_)
        return;
    resetIfReplaced();
    level_ = level;
    QSettings().setValue(kLevelKey, static_cast<int>(level));
    emit levelChanged();
    // Results of different levels must not be mixed.
    const bool wasRunning = state_ == Running;
    reset();
    if (wasRunning)
        start();
}

void GameAnalysis::setFollowsBoard(bool follows)
{
    if (follows == followsBoard_)
        return;
    resetIfReplaced();
    followsBoard_ = follows;
    emit followsBoardChanged();
    searchNext();
}

void GameAnalysis::start()
{
    resetIfReplaced();
    if (isLocked() || state_ == Running || state_ == Finished)
        return;
    failed_.reset();
    setState(Running);
    searchNext();
}

void GameAnalysis::pause()
{
    resetIfReplaced();
    if (state_ != Running)
        return;
    setState(Paused);
    searchNext();
}

void GameAnalysis::setLocked(bool locked)
{
    if (locked == isLocked())
        return;
    analyzer_->setLocked(locked);
    reset();
    emit lockedChanged();
}

// Whoever receives a signal may read everything and call everything. That is why all values are final before
// the first signal, and why nothing relies on earlier values after a signal.
void GameAnalysis::reset()
{
    analyzer_->cancel();
    shownStart_ = &session_->game().node(core::Game::kStart);
    searched_.reset();
    failed_.reset();
    results_.clear();
    accuracy_ = {};
    updatePosition();
    const bool stateChanges = state_ != Idle || !errorText_.isEmpty();
    state_ = Idle;
    errorText_.clear();

    moves_.show(session_->game());
    if (stateChanges)
        emit stateChanged();
    emit progressChanged();
    emit positionChanged();
    searchNext();
}

// Others may hear about a new game first and call this object from there. The nodes of two games never have the
// same address, because the session creates the new one before it drops the old one.
void GameAnalysis::resetIfReplaced()
{
    if (shownStart_ != &session_->game().node(core::Game::kStart))
        reset();
}

// Interrupts a running search only if something more important has to be done.
void GameAnalysis::searchNext()
{
    while (!isLocked()) {
        const std::optional<NodeId> next = nextNode();
        if (next) {
            if (const std::optional<core::Evaluation> end = core::evaluationAtEnd(session_->game(), *next)) {
                store(*next, toAnalysis(*end));
                continue;
            }
        } else if (state_ == Running) {
            setState(Finished);
            continue;
        }
        if (next == searched_)
            return;
        searched_ = next;
        if (next)
            analyzer_->analyze(enginePosition(session_->game(), *next), searchSettings(static_cast<AnalysisLevel>(level_)));
        else
            analyzer_->cancel();
        return;
    }
}

std::optional<GameAnalysis::NodeId> GameAnalysis::nextNode() const
{
    const NodeId shown = session_->currentNode();
    const std::vector<NodeId> &line = session_->game().mainLine();
    const bool belongsToGame = session_->game().node(shown).played || shown == core::Game::kStart;
    if ((followsBoard_ || (state_ == Running && belongsToGame)) && shown != failed_ && !results_.contains(shown))
        return shown;
    if (state_ != Running)
        return std::nullopt;
    // Backwards, because the engine still remembers the later positions when it evaluates the earlier ones.
    // Lichess does the same.
    const auto open = std::find_if(line.rbegin(), line.rend(), [this](NodeId id) { return !results_.contains(id); });
    return open == line.rend() ? std::nullopt : std::optional(*open);
}

void GameAnalysis::store(NodeId id, const Analysis &analysis)
{
    results_.insert(id, analysis);
    updatePosition();
    const std::vector<NodeId> &line = session_->game().mainLine();
    if (const auto found = std::ranges::find(line, id); found != line.end()) {
        moves_.setAnalysis(static_cast<int>(found - line.begin()), analysis);
        accuracy_ = moves_.accuracy();
        emit progressChanged();
    }
    emit positionChanged();
}

void GameAnalysis::updatePosition()
{
    const NodeId shown = session_->currentNode();
    position_ = {};
    openingName_.clear();
    openingCode_.clear();
    if (isLocked())
        return;
    if (const auto known = results_.constFind(shown); known != results_.cend())
        position_ = positionEvaluation(session_->game().node(shown).position, *known, true);
    if (const std::optional<core::Opening> opening = core::openingAt(session_->game(), shown)) {
        openingName_ = QString::fromUtf8(opening->name.data(), opening->name.size());
        openingCode_ = QString::fromUtf8(opening->eco.data(), opening->eco.size());
    }
}

void GameAnalysis::setState(State state, const QString &errorText)
{
    if (state == state_ && errorText == errorText_)
        return;
    state_ = state;
    errorText_ = errorText;
    emit stateChanged();
}

void GameAnalysis::handlePosition()
{
    failed_.reset();
    updatePosition();
    if (state_ != Failed)
        setState(state_); // The error concerned the previous position.
    emit positionChanged();
    searchNext();
}

void GameAnalysis::handleUpdate(const Analysis &analysis)
{
    if (searched_ != static_cast<NodeId>(session_->currentNode()))
        return;
    position_ = positionEvaluation(session_->board()->position(), analysis, false);
    emit positionChanged();
}

void GameAnalysis::handleResult(const Analysis &analysis)
{
    const NodeId id = *searched_;
    searched_.reset();
    store(id, analysis);
    searchNext();
}

void GameAnalysis::handleFailure(const EngineError &error)
{
    qWarning("Analysis failed: %s", qPrintable(error.details));
    failed_ = searched_;
    searched_.reset();
    setState(state_ == Running ? Failed : state_, engineErrorText(error.code));
}
