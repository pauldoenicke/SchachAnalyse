// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/uci/uci_engine.h"

#include "engine/uci/uci_parser.h"

#include <algorithm>
#include <utility>

namespace {

// Greatest depth of Stockfish. "go infinite" does not fit: after this depth, or in a position
// without moves, Stockfish then waits for "stop" in a busy loop at full load.
constexpr int maximumDepth = 245;

} // namespace

UciEngine::UciEngine(ChannelFactory createChannel, const UciSettings &settings, QObject *parent)
    : Engine(parent)
    , m_createChannel(std::move(createChannel))
    , m_settings(settings)
{
    m_deadline.setSingleShot(true);
    connect(&m_deadline, &QTimer::timeout, this, &UciEngine::handleTimeout);
    connect(&m_pingTimer, &QTimer::timeout, this, &UciEngine::ping);
}

UciEngine::~UciEngine()
{
    delete m_channel;
}

void UciEngine::start()
{
    if (m_phase != Phase::Closed)
        return;
    m_phase = Phase::Greeting;
    m_greetedIdentity = {};
    m_greetedLimits = {};
    m_sentOptions.reset();
    m_rejection.clear();

    m_channel = m_createChannel(this);
    connect(m_channel, &UciChannel::lineReceived, this, &UciEngine::handleLine);
    connect(m_channel, &UciChannel::closed, this, &UciEngine::handleClosed);
    connect(m_channel, &UciChannel::loading, this, &UciEngine::handleLoading);
    m_channel->open();
    send(QStringLiteral("uci"));
    m_deadline.start(m_settings.startTimeout);
    setStarting();
}

void UciEngine::discard()
{
    close();
    // Also those that have failed before and have not ended yet
    for (UciChannel *channel : findChildren<UciChannel *>(Qt::FindDirectChildrenOnly))
        channel->setParent(parent());
    Engine::discard();
}

void UciEngine::beginSearch(SearchId search, const Position &position, const SearchLimit &limit)
{
    m_pending = Request{search, position, limit};
    if (m_phase == Phase::Idle)
        startPending();
    else if (m_phase == Phase::Searching)
        sendStop();
}

void UciEngine::endSearch()
{
    if (m_pending) {
        const SearchId search = m_pending->search;
        m_pending.reset();
        QMetaObject::invokeMethod(
            this, [this, search] { reportFinished(search, {}, {}); }, Qt::QueuedConnection);
    } else if (m_phase == Phase::Searching) {
        sendStop();
    }
}

void UciEngine::send(const QString &line)
{
    m_channel->send(line.toUtf8());
}

void UciEngine::handleLine(const QString &line)
{
    m_awaitsReply = false;

    // Stockfish exits on an impossible position and states the reason first.
    if (line.startsWith(u"info string CRITICAL ERROR")) {
        m_rejection = line.section(u' ', 2);
        return;
    }
    if (m_phase == Phase::Greeting) {
        handleGreeting(line);
        return;
    }
    if (m_phase != Phase::Searching && m_phase != Phase::Stopping)
        return;

    if (const std::optional<SearchLine> searchLine = UciParser::searchLine(line)) {
        if (const std::optional<Analysis> analysis = m_collector.add(*searchLine))
            reportUpdate(m_running, *analysis);
    } else if (const std::optional<QString> move = UciParser::bestMove(line)) {
        m_deadline.stop();
        m_pingTimer.stop();
        m_phase = Phase::Idle;
        const SearchId search = std::exchange(m_running, 0);
        if (m_pending)
            startPending();
        else
            reportFinished(search, m_collector.finish(), *move);
    }
}

void UciEngine::handleGreeting(const QString &line)
{
    if (line.startsWith(u"id name ")) {
        m_greetedIdentity = UciParser::identity(line.sliced(8));
    } else if (line == u"uciok") {
        m_deadline.stop();
        m_phase = Phase::Idle;
        OptionRange &hash = m_greetedLimits.hashMb;
        hash.maximum = qMax(hash.minimum, qMin(hash.maximum, m_settings.maximumHashMb));
        setIdentity(m_greetedIdentity, m_greetedLimits);
        setReady();
        if (m_pending && m_phase == Phase::Idle)
            startPending();
    } else {
        UciParser::readOption(line, m_greetedLimits);
    }
}

void UciEngine::handleLoading(qint64 received, qint64 total)
{
    if (m_phase != Phase::Greeting)
        return;
    // A slow download is fine as long as it makes progress.
    m_deadline.start(m_settings.startTimeout);
    emit loading(received, total);
}

void UciEngine::handleClosed(const EngineError &error)
{
    const SearchId search = m_running;
    const QString rejection = m_rejection;
    const std::optional<Request> pending = m_pending;
    close();

    if (search && !rejection.isEmpty()) {
        // Only the position was wrong. The engine restarts and stays usable.
        m_pending = pending;
        start();
        reportFailure(search, {EngineError::Code::InvalidPosition, rejection});
    } else {
        setFailed(error);
    }
}

void UciEngine::handleTimeout()
{
    // With a limit the search ends on its own. If it does not do so in time, it still gets a "stop".
    // That is no use for a number of nodes, because the result would be a different one.
    if (m_phase == Phase::Searching && m_stopsAtDeadline)
        sendStop();
    else
        failNotResponding();
}

void UciEngine::ping()
{
    if (m_awaitsReply) {
        failNotResponding();
        return;
    }
    m_awaitsReply = true;
    send(QStringLiteral("isready"));
}

void UciEngine::startPending()
{
    const Request request = *std::exchange(m_pending, std::nullopt);
    m_running = request.search;
    m_rejection.clear();
    m_phase = Phase::Searching;

    sendOptions();
    m_collector = AnalysisCollector(request.position, m_sentOptions->multiPv);

    if (request.limit.nodes)
        send(QStringLiteral("ucinewgame"));
    QString position = QStringLiteral("position fen ") + request.position.fen;
    if (!request.position.moves.isEmpty())
        position += QStringLiteral(" moves ") + request.position.moves.join(u' ');
    send(position);

    QString go = QStringLiteral("go depth %1")
                     .arg(std::clamp(request.limit.depth.value_or(maximumDepth), 1, maximumDepth));
    m_stopsAtDeadline = request.limit.time.has_value();
    if (request.limit.nodes) {
        const quint64 nodes = qMax<quint64>(1, *request.limit.nodes);
        go += QStringLiteral(" nodes %1").arg(nodes);
        m_deadline.start(std::chrono::seconds(nodes / m_settings.slowestNodesPerSecond) + m_settings.replyTimeout);
    }
    if (request.limit.time) {
        const qint64 time = qMax<qint64>(1, request.limit.time->count());
        go += QStringLiteral(" movetime %1").arg(time);
        m_deadline.start(std::chrono::milliseconds(time) + m_settings.replyTimeout);
    }
    send(go);
    m_awaitsReply = false;
    m_pingTimer.start(m_settings.replyTimeout);
}

void UciEngine::sendOptions()
{
    const EngineOptions options = clampOptions(Engine::options(), limits());
    const auto sendOption = [this](const QString &name, int value) {
        send(QStringLiteral("setoption name %1 value %2").arg(name).arg(value));
    };
    // Threads and Hash make Stockfish reallocate its memory, so send them only on changes.
    if (!m_sentOptions || m_sentOptions->threads != options.threads)
        sendOption(QStringLiteral("Threads"), options.threads);
    if (!m_sentOptions || m_sentOptions->hashMb != options.hashMb)
        sendOption(QStringLiteral("Hash"), options.hashMb);
    if (!m_sentOptions || m_sentOptions->multiPv != options.multiPv)
        sendOption(QStringLiteral("MultiPV"), options.multiPv);
    m_sentOptions = options;
}

void UciEngine::sendStop()
{
    m_phase = Phase::Stopping;
    send(QStringLiteral("stop"));
    m_deadline.start(m_settings.replyTimeout);
}

void UciEngine::close()
{
    m_deadline.stop();
    m_pingTimer.stop();
    m_phase = Phase::Closed;
    m_running = 0;
    m_pending.reset();
    if (m_channel)
        std::exchange(m_channel, nullptr)->discard();
}

void UciEngine::failNotResponding()
{
    close();
    setFailed({EngineError::Code::NotResponding, QStringLiteral("Engine does not respond")});
}
