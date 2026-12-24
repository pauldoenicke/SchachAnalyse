// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/analysis_collector.h"
#include "engine/uci/uci_channel.h"

#include <QTimer>

#include <functional>
#include <limits>

struct UciSettings {
    // How long the engine may take to start, without the time of a download that makes progress.
    std::chrono::milliseconds startTimeout{30'000};
    // How long the engine may stay silent after "isready" and "stop".
    std::chrono::milliseconds replyTimeout{10'000};
    // A search with a number of nodes that is slower than this hangs. Even phones are many times faster.
    quint64 slowestNodesPerSecond = 5'000;
    // Upper bound in case the engine reports more than the system can provide.
    int maximumHashMb = std::numeric_limits<int>::max();
};

// Speaks UCI with an engine at the other end of a UciChannel.
class UciEngine final : public Engine
{
    Q_OBJECT

public:
    using ChannelFactory = std::function<UciChannel *(QObject *parent)>;

    explicit UciEngine(ChannelFactory createChannel, const UciSettings &settings = {},
                       QObject *parent = nullptr);
    ~UciEngine() override;

    void start() override;
    void discard() override;

protected:
    void beginSearch(SearchId search, const Position &position, const SearchLimit &limit) override;
    void endSearch() override;

private:
    enum class Phase { Closed, Greeting, Idle, Searching, Stopping };
    struct Request {
        SearchId search;
        Position position;
        SearchLimit limit;
    };

    void send(const QString &line);
    void handleLine(const QString &line);
    void handleGreeting(const QString &line);
    void handleLoading(qint64 received, qint64 total);
    void handleClosed(const EngineError &error);
    void handleTimeout();
    void ping();
    void startPending();
    void sendOptions();
    void sendStop();
    void close();
    void failNotResponding();

    const ChannelFactory m_createChannel;
    const UciSettings m_settings;
    UciChannel *m_channel = nullptr;
    Phase m_phase = Phase::Closed;

    std::optional<Request> m_pending; // waits for the running search to end
    SearchId m_running = 0;
    AnalysisCollector m_collector;

    EngineIdentity m_greetedIdentity;
    EngineLimits m_greetedLimits;
    std::optional<EngineOptions> m_sentOptions;
    QString m_rejection;

    bool m_stopsAtDeadline = false; // Otherwise a running search has failed then.
    QTimer m_deadline; // for the start, the end after "stop" and searches with a limit
    QTimer m_pingTimer; // detects a hanging engine even during an unlimited search
    bool m_awaitsReply = false;
};
