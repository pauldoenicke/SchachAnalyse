// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/game_analysis.h"

#include "analysis/engine_error_text.h"
#include "analysis/engine_result.h"

#include <QElapsedTimer>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

const auto kLevelKey = QStringLiteral("analysis/level");
const auto kFollowsBoardKey = QStringLiteral("analysis/followsBoard");
const auto kSpeedKey = QStringLiteral("analysis/nodesPerSecond");
constexpr double kTypicalSpeed = 500'000; // until the first analysis
constexpr int kBatchMs = 8; // half a frame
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
    auto *session = engine->singletonInstance<GameSession *>("OwlMate", "GameSession");
    auto *settings = engine->singletonInstance<AnalysisSettings *>("OwlMate", "AnalysisSettings");
    auto *analyzers = new AnalyzerPool([settings] { return settings->createEngine(); }, AnalysisCache(cacheFile(), kCacheBytes));
    auto *analysis = new GameAnalysis(session, settings, analyzers);
    analyzers->setParent(analysis);
    return analysis;
}

GameAnalysis::GameAnalysis(GameSession *session, AnalysisSettings *settings, AnalyzerPool *analyzers, QObject *parent)
    : QObject(parent), session_(session), settings_(settings), analyzers_(analyzers)
{
    level_ = static_cast<Level>(std::clamp<int>(QSettings().value(kLevelKey, static_cast<int>(defaultLevel())).toInt(), Fast, Thorough));
    followsBoard_ = QSettings().value(kFollowsBoardKey, false).toBool();
    nodesPerSecond_ = qMax(1.0, QSettings().value(kSpeedKey, kTypicalSpeed).toDouble());

    usedEngine_ = settings_->engine();
    runningEngine_ = usedEngine_;

    connect(session_, &GameSession::gameChanged, this, [this] {
        resetIfReplaced();
        emit gameChanged();
    });
    // Queued, because a new game first reports its position and only then gameChanged(). Until then, the
    // results still belong to the old game.
    connect(session_, &GameSession::positionChanged, this, &GameAnalysis::handlePosition, Qt::QueuedConnection);
    connect(settings_, &AnalysisSettings::changed, this, [this] {
        resetIfReplaced();
        updatePosition();
        emit positionChanged();
        searchNext();
    });
    connect(settings_, &AnalysisSettings::changed, this, &GameAnalysis::expectedSecondsChanged);
    connect(settings_, &AnalysisSettings::engineChanged, this, &GameAnalysis::adoptChoice);
    connect(settings_, &AnalysisSettings::enginesChanged, this, [this] {
        if (!settings_->hasVariant(runningEngine_))
            abandonEngine();
    });
    connect(analyzers_, &AnalyzerPool::proven, this, [this] {
        if (state_ != Running)
            return;
        // Known results come first and in the usual order, then all engines begin.
        cancelSearches();
        useRemembered();
        searchNext();
    });
    connect(analyzers_, &AnalyzerPool::loading, this, [this](qint64 received, qint64 total) {
        setDownload(total > 0 ? static_cast<double>(received) / static_cast<double>(total) : 0);
    });
    connect(analyzers_, &AnalyzerPool::updated, this, &GameAnalysis::handleUpdate);
    connect(analyzers_, &AnalyzerPool::finished, this, &GameAnalysis::handleResult);
    connect(analyzers_, &AnalyzerPool::failed, this, &GameAnalysis::handleFailure);
    reset();
}

void GameAnalysis::setLevel(Level level)
{
    if (level == level_)
        return;
    resetIfReplaced();
    level_ = level;
    QSettings().setValue(kLevelKey, static_cast<int>(level));
    emit levelChanged();
    adoptChoice();
}

// Results of different levels or engines must not be mixed. What the user has already waited for stays until
// the next start.
void GameAnalysis::adoptChoice()
{
    resetIfReplaced();
    if (sharedGame_) {
        // The results come from elsewhere. Only the own searches of the board change.
        cancelSearches();
        analyzers_->discardEngines();
        runningEngine_ = settings_->engine();
        searchNext();
        emit outdatedChanged();
        return;
    }
    if (state_ == Idle || state_ == Running) {
        const bool wasRunning = state_ == Running;
        reset();
        if (wasRunning)
            start();
    }
    emit outdatedChanged();
}

// The engine can no longer be used, although the results come from it. Nothing of another one is added to them:
// complete ones stay, and only the board gets the new engine. All others begin again.
void GameAnalysis::abandonEngine()
{
    if (state_ == Finished || sharedGame_) {
        cancelSearches();
        analyzers_->discardEngines();
        runningEngine_ = settings_->engine();
        searchNext();
        return;
    }
    const bool wasRunning = state_ == Running;
    reset();
    if (wasRunning)
        start();
}

// A version that the user has added may stop working, for example after an update of the system.
bool GameAnalysis::replaceBrokenEngine(const EngineError &error)
{
    const bool starts = analyzers_->isProven() && error.code != EngineError::Code::ProgramMissing
        && error.code != EngineError::Code::ProgramNotStartable && error.code != EngineError::Code::NotForThisDevice;
    if (starts || (runningEngine_ == settings_->engine() && !settings_->fallBack()))
        return false;
    // Otherwise adoptChoice() has already taken care of it.
    if (runningEngine_ != settings_->engine())
        abandonEngine();
    return true;
}

void GameAnalysis::setFollowsBoard(bool follows)
{
    if (follows == followsBoard_)
        return;
    resetIfReplaced();
    followsBoard_ = follows;
    QSettings().setValue(kFollowsBoardKey, follows);
    updatePosition();
    emit followsBoardChanged();
    emit positionChanged();
    searchNext();
}

QString GameAnalysis::errorText() const
{
    return isPossible() ? errorText_ : engineErrorText(EngineError::Code::NotForThisDevice);
}

void GameAnalysis::start()
{
    resetIfReplaced();
    if (!isPossible() || isLocked() || state_ == Running || (state_ == Finished && !isOutdated()))
        return;
    if (sharedGame_) {
        setState(Running);
        searchNext();
        return;
    }
    if (isOutdated()) {
        reset();
        // Somebody may have reacted to its signals.
        if (isLocked() || state_ != Idle)
            return;
    }
    failed_.reset();
    lostEngines_ = 0;
    setState(Running);
    // If the first engine still runs, a known game does not need any others.
    useRemembered();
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

void GameAnalysis::retry()
{
    resetIfReplaced();
    if (state_ == Failed) {
        start();
        return;
    }
    failed_.reset();
    setState(state_);
    searchNext();
}

int GameAnalysis::expectedSeconds(Level level) const
{
    const SearchSettings settings = gameSearch(static_cast<AnalysisLevel>(level));
    const double rounds = std::ceil(static_cast<double>(positionCount()) / settings_->gameEngines());
    return static_cast<int>(std::ceil(rounds * static_cast<double>(*settings.limit.nodes) / nodesPerSecond_));
}

void GameAnalysis::setShared(bool game, bool board)
{
    resetIfReplaced();
    if (game == sharedGame_ && board == sharedBoard_)
        return;
    const bool gameChanges = game != sharedGame_;
    sharedGame_ = game;
    sharedBoard_ = board;
    if (gameChanges)
        emit sharedChanged();
    // During a game against a friend nothing searches. Afterwards the own analysis has to work again.
    if (isLocked())
        return;
    if (game && gameChanges) {
        // Both apps show the same, so nothing of the own analysis stays.
        reset();
        setState(Running);
    } else if (gameChanges && (!knowsWholeGame() || isOutdated())) {
        reset();
        start();
    }
    emit outdatedChanged();
    updatePosition();
    emit positionChanged();
    searchNext();
}

void GameAnalysis::takeShared(core::Game::NodeId node, const Analysis &analysis, bool forGame)
{
    resetIfReplaced();
    if (isLocked() || analysis.variations.isEmpty() || (forGame ? !sharedGame_ : !sharedBoard_))
        return;
    const std::vector<NodeId> &line = session_->game().mainLine();
    if (forGame && std::ranges::find(line, node) == line.end())
        return;
    storeResult({node, static_cast<int>(analysis.variations.size()), forGame}, analysis, false);
    searchNext();
}

std::optional<Analysis> GameAnalysis::gameResult(core::Game::NodeId node) const
{
    const auto result = results_.constFind(node);
    return result == results_.cend() ? std::nullopt : std::optional(*result);
}

std::optional<Analysis> GameAnalysis::details(core::Game::NodeId node) const
{
    const auto details = details_.constFind(node);
    return details == details_.cend() ? std::nullopt : std::optional(details->second);
}

bool GameAnalysis::knowsWholeGame() const
{
    return std::ranges::all_of(session_->game().mainLine(), [this](NodeId id) { return results_.contains(id); });
}

void GameAnalysis::setLocked(bool locked)
{
    if (locked == isLocked())
        return;
    analyzers_->setLocked(locked);
    settings_->setLocked(locked);
    session_->setLocked(locked);
    reset();
    emit lockedChanged();
}

// Whoever receives a signal may read everything and call everything. That is why all values are final before
// the first signal, and why nothing relies on earlier values after a signal.
void GameAnalysis::reset()
{
    cancelSearches();
    const bool wasOutdated = isOutdated();
    if (runningEngine_ != settings_->engine()) {
        analyzers_->discardEngines();
        possible_ = true;
    }
    usedLevel_ = level_;
    usedEngine_ = settings_->engine();
    runningEngine_ = usedEngine_;
    shownStart_ = &session_->game().node(core::Game::kStart);
    failed_.reset();
    results_.clear();
    details_.clear();
    accuracy_ = {};
    progressPending_ = false;
    moreRemembered_ = false;
    const bool downloaded = std::exchange(download_, -1) >= 0;
    updatePosition();
    const bool stateChanges = state_ != Idle || !errorText_.isEmpty();
    state_ = Idle;
    errorText_.clear();

    moves_.show(session_->game());
    if (wasOutdated)
        emit outdatedChanged();
    if (downloaded)
        emit downloadChanged();
    if (stateChanges)
        emit stateChanged();
    emit progressChanged();
    emit expectedSecondsChanged();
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

// How many engines the analysis of the game uses at most
int GameAnalysis::engineCount() const
{
    return qMax(1, settings_->gameEngines() - lostEngines_);
}

// Interrupts a running search only if something more important has to be done.
void GameAnalysis::searchNext()
{
    while (!isLocked()) {
        // The first one shows whether there is any at all. No others start as long as they may not be needed.
        int engines = state_ == Running && analyzers_->isProven() ? engineCount() : 1;
        if (moreRemembered_)
            engines = std::clamp(static_cast<int>(searched_.size()), 1, engines);
        const std::vector<Search> next = nextSearches(engines);
        if (next.empty() && state_ == Running && (!sharedGame_ || knowsWholeGame())) {
            if (!sharedGame_)
                measureSpeed(); // The results of another device say nothing about this one.
            setState(Finished);
            emit expectedSecondsChanged();
            continue;
        }
        const auto ended = std::ranges::find_if(next, [this](const Search &search) {
            return core::evaluationAtEnd(session_->game(), search.node).has_value();
        });
        if (ended != next.end()) {
            storeResult(*ended, toAnalysis(*core::evaluationAtEnd(session_->game(), ended->node)));
            continue;
        }

        searched_.resize(qMax<std::size_t>(searched_.size(), engines));
        for (std::size_t engine = 0; engine < searched_.size(); ++engine) {
            std::optional<Search> &search = searched_[engine];
            if (search && (static_cast<int>(engine) >= engines || std::ranges::find(next, *search) == next.end())) {
                search.reset();
                analyzers_->cancel(static_cast<int>(engine));
            }
        }
        searched_.resize(engines);
        for (const Search &search : next) {
            if (std::ranges::find(searched_, std::optional(search)) != searched_.end())
                continue;
            const auto free = std::ranges::find_if(searched_, [](const std::optional<Search> &running) { return !running; });
            *free = search;
            analyzers_->analyze(enginePosition(session_->game(), search.node), settingsFor(search),
                                static_cast<int>(free - searched_.begin()));
        }
        analyzers_->keepOnly(engines);
        return;
    }
}

void GameAnalysis::cancelSearches()
{
    for (std::size_t engine = 0; engine < searched_.size(); ++engine)
        analyzers_->cancel(static_cast<int>(engine));
    searched_.clear();
}

SearchSettings GameAnalysis::settingsFor(const Search &search) const
{
    const auto level = static_cast<AnalysisLevel>(usedLevel_);
    const SearchSettings game = gameSearch(level);
    if (search.forGame)
        return game;
    // What the other engines leave over
    const int others = state_ == Running ? engineCount() - 1 : 0;
    return {boardLimit(level), {.threads = settings_->threads() - others * game.options.threads,
                                .hashMb = settings_->memory() - others * game.options.hashMb,
                                .multiPv = search.variations}};
}

std::optional<Analysis> GameAnalysis::knownWithoutEngine(const Search &search)
{
    if (const std::optional<core::Evaluation> end = core::evaluationAtEnd(session_->game(), search.node))
        return toAnalysis(*end);
    return analyzers_->remembered(enginePosition(session_->game(), search.node), settingsFor(search));
}

// A game that is opened again has hundreds of known positions. One turn of the event loop and one signal for
// each of them would take seconds.
void GameAnalysis::useRemembered()
{
    QElapsedTimer time;
    time.start();
    bundling_ = true;
    moreRemembered_ = true;
    std::optional<Search> board; // unknown, but the game may still be known
    while (state_ == Running && moreRemembered_ && time.elapsed() < kBatchMs) {
        // All others are already being searched.
        const std::vector<Search> next = nextSearches(static_cast<int>(searched_.size()) + 1 + (board ? 1 : 0));
        const auto open = std::ranges::find_if(next, [&](const Search &search) {
            return search != board && std::ranges::find(searched_, std::optional(search)) == searched_.end();
        });
        const std::optional<Analysis> analysis = open == next.end() ? std::nullopt : knownWithoutEngine(*open);
        if (analysis)
            storeResult(*open, *analysis);
        else if (open != next.end() && !open->forGame)
            board = *open;
        else
            moreRemembered_ = false;
    }
    if (state_ != Running)
        moreRemembered_ = false;
    bundling_ = false;
    finishProgress();
}

// The most important ones, at most this many
std::vector<GameAnalysis::Search> GameAnalysis::nextSearches(int count) const
{
    std::vector<Search> searches;
    if (!possible_)
        return searches;
    if (const std::optional<Search> board = nextBoardSearch())
        searches.push_back(*board);
    const std::vector<NodeId> &line = session_->game().mainLine();
    // Backwards, so that the end of the game, where most is decided, comes first.
    for (auto id = line.rbegin(); state_ == Running && !sharedGame_ && id != line.rend() && std::ssize(searches) < count; ++id) {
        const Search search{*id, kGameVariations, true};
        if (!results_.contains(*id) && std::ranges::find(searches, search) == searches.end())
            searches.push_back(search);
    }
    return searches;
}

std::optional<GameAnalysis::Search> GameAnalysis::nextBoardSearch() const
{
    const NodeId shown = session_->currentNode();
    if ((!followsBoard_ && state_ != Running && state_ != Finished) || shown == failed_)
        return std::nullopt;
    const std::vector<NodeId> &line = session_->game().mainLine();
    // A position without a game has no classes that have to be the same everywhere.
    const bool inGame = std::ranges::find(line, shown) != line.end() && (line.size() > 1 || state_ == Running);
    if (inGame && !results_.contains(shown))
        return sharedGame_ ? std::nullopt : std::optional(Search{shown, kGameVariations, true});
    if (sharedBoard_)
        return std::nullopt;

    const int wanted = followsBoard_ ? qMax(settings_->lineCount(), kGameVariations) : kGameVariations;
    const auto details = details_.constFind(shown);
    const int asked = details != details_.cend() ? details->first : inGame ? kGameVariations : 0;
    // With fewer than asked for, there are no more legal moves.
    if (wanted <= asked || (asked > 0 && known(shown)->variations.size() < asked))
        return std::nullopt;
    return Search{shown, wanted, false};
}

const Analysis *GameAnalysis::known(NodeId id) const
{
    if (const auto details = details_.constFind(id); details != details_.cend())
        return &details->second;
    const auto result = results_.constFind(id);
    return result == results_.cend() ? nullptr : &*result;
}

void GameAnalysis::storeResult(const Search &search, const Analysis &analysis, bool own)
{
    const bool shown = search.node == static_cast<NodeId>(session_->currentNode());
    if (search.forGame)
        results_.insert(search.node, analysis);
    else
        details_.insert(search.node, {search.variations, analysis});
    if (shown)
        updatePosition();
    if (search.forGame) {
        const std::vector<NodeId> &line = session_->game().mainLine();
        moves_.setAnalysis(static_cast<int>(std::ranges::find(line, search.node) - line.begin()), analysis);
        accuracy_ = moves_.accuracy();
        progressPending_ = true;
        if (!bundling_)
            finishProgress();
    }
    if (shown)
        emit positionChanged();
    if (own)
        emit resultFound(search.node, search.forGame);
}

void GameAnalysis::finishProgress()
{
    if (std::exchange(progressPending_, false))
        emit progressChanged();
}

void GameAnalysis::updatePosition()
{
    const NodeId shown = session_->currentNode();
    position_ = {};
    openingName_.clear();
    openingCode_.clear();
    if (isLocked())
        return;
    if (const Analysis *analysis = known(shown))
        setPosition(*analysis, true);
    if (const std::optional<core::Opening> opening = core::openingAt(session_->game(), shown)) {
        openingName_ = QString::fromUtf8(opening->name.data(), opening->name.size());
        openingCode_ = QString::fromUtf8(opening->eco.data(), opening->eco.size());
    }
}

void GameAnalysis::setPosition(const Analysis &analysis, bool complete)
{
    position_ = positionEvaluation(session_->game().node(session_->currentNode()).position, analysis, complete);
    position_.node = session_->currentNode();
    position_.lines = position_.lines.first(qMin<qsizetype>(position_.lines.size(), settings_->lineCount()));
}

void GameAnalysis::setDownload(double share)
{
    if (share == download_)
        return;
    download_ = share;
    emit downloadChanged();
}

void GameAnalysis::setState(State state, const QString &errorText)
{
    if (state == state_ && errorText == errorText_)
        return;
    state_ = state;
    errorText_ = errorText;
    finishProgress();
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

void GameAnalysis::handleUpdate(const Analysis &analysis, int engine)
{
    const bool downloaded = std::exchange(download_, -1) >= 0;
    const NodeId shown = session_->currentNode();
    // A search for more variations starts at the beginning, but does not replace what is already better.
    const Analysis *better = known(shown);
    const bool useful = searched_[engine]->node == shown && (!better || better->depth <= analysis.depth);
    if (useful)
        setPosition(analysis, false);
    if (downloaded)
        emit downloadChanged();
    if (useful)
        emit positionChanged();
}

void GameAnalysis::handleResult(const Analysis &analysis, int engine)
{
    const bool downloaded = std::exchange(download_, -1) >= 0;
    const Search search = *std::exchange(searched_[engine], std::nullopt);
    storeResult(search, analysis);
    if (downloaded)
        emit downloadChanged();
    useRemembered();
    searchNext();
}

void GameAnalysis::handleFailure(const EngineError &error, int engine)
{
    qWarning("Analysis failed: %s", qPrintable(error.details));
    const std::optional<Search> search = std::exchange(searched_[engine], std::nullopt);
    if (engine > 0) {
        // The system may not have enough memory for all of them. The others take over the position.
        ++lostEngines_;
        searchNext();
        return;
    }
    if (replaceBrokenEngine(error))
        return;
    const bool downloaded = std::exchange(download_, -1) >= 0;
    failed_ = search ? std::optional(search->node) : std::nullopt;
    cancelSearches();
    possible_ = error.code != EngineError::Code::NotForThisDevice;
    // In a presentation, the results of the game come from the other app anyway.
    setState(state_ == Running && !sharedGame_ ? Failed : state_, engineErrorText(error.code));
    if (downloaded)
        emit downloadChanged();
}

// Also counts results from the cache, because they come from this device as well.
void GameAnalysis::measureSpeed()
{
    double nodes = 0;
    double seconds = 0;
    for (const Analysis &result : std::as_const(results_)) {
        if (result.nodes > 0 && result.nodesPerSecond > 0) {
            nodes += static_cast<double>(result.nodes);
            seconds += static_cast<double>(result.nodes) / static_cast<double>(result.nodesPerSecond);
        }
    }
    if (seconds == 0)
        return;
    nodesPerSecond_ = nodes / seconds;
    QSettings().setValue(kSpeedKey, nodesPerSecond_);
}
