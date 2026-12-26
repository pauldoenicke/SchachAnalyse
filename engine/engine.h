// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/analysis.h"

#include <QObject>

struct EngineOptions {
    int threads = 1;
    int hashMb = 16;
    int multiPv = 1;
    bool operator==(const EngineOptions &) const = default;
};

struct OptionRange {
    int minimum = 1;
    int maximum = 1;
};

struct EngineLimits {
    OptionRange threads;
    OptionRange hashMb;
    OptionRange multiPv;
};

// Moves values outside the limits to the nearest limit.
EngineOptions clampOptions(const EngineOptions &options, const EngineLimits &limits);

struct EngineIdentity {
    QString name; // "Stockfish"
    QString version; // "19", in the browser "19 Lite WASM"
};

struct EngineError {
    enum class Code {
        ProgramMissing,
        ProgramNotStartable,
        NotForThisDevice, // Its memory pages are larger than the program supports. Trying again is of no use.
        NotResponding,
        Crashed,
        NotRunning,
        InvalidPosition,
    };
    Code code;
    QString details; // for logs, the user interface translates the code
};

// Chess engine. All calls return immediately, results arrive as signals in the thread of the
// object. Deleting it also ends the engine. createEngine() provides an instance.
class Engine : public QObject
{
    Q_OBJECT

public:
    enum class State { Stopped, Starting, Ready, Searching, Failed };
    Q_ENUM(State)
    using SearchId = quint64;

    // Also possible again after a failure (Failed).
    virtual void start() = 0;

    State state() const;
    // Reason for Failed.
    EngineError error() const { return m_error; }

    // Both are known from Ready on.
    EngineIdentity identity() const { return m_identity; }
    EngineLimits limits() const { return m_limits; }

    // Ends the engine without waiting for it, unlike the destructor. No signals follow, and the object deletes
    // itself. The parent takes over what takes longer, and waits for it once it is deleted itself.
    virtual void discard();

    // Applies from the next search on, clamped to limits().
    void setOptions(const EngineOptions &options) { m_options = options; }
    EngineOptions options() const { return m_options; }

    // Ends a running search and begins a new one, or, while starting, begins as soon as the engine
    // is ready. Every search ends with exactly one finished or searchFailed, unless a new one
    // replaces it first: then nothing more arrives for the old one.
    SearchId analyze(const Position &position, const SearchLimit &limit = {});

    // Ends the running search, finished arrives with the last snapshot.
    void stop();

signals:
    void stateChanged(Engine::State state);
    // Progress in bytes while Starting, only if the engine has to be downloaded first.
    void loading(qint64 received, qint64 total);
    void updated(Engine::SearchId search, const Analysis &analysis);
    // The best move can differ from the first move of the first variation if the search ends in the
    // middle of a depth. It is empty if there is no legal move.
    void finished(Engine::SearchId search, const Analysis &analysis, const QString &bestMove);
    void searchFailed(Engine::SearchId search, const EngineError &error);

protected:
    using QObject::QObject;

    // An older search has to be ended. The form of the position has been checked.
    virtual void beginSearch(SearchId search, const Position &position, const SearchLimit &limit) = 0;
    virtual void endSearch() = 0;

    void setIdentity(const EngineIdentity &identity, const EngineLimits &limits);
    void setStarting();
    void setReady();
    void setFailed(const EngineError &error);

    // Reports about a replaced search are dropped here.
    void reportUpdate(SearchId search, const Analysis &analysis);
    void reportFinished(SearchId search, const Analysis &analysis, const QString &bestMove);
    void reportFailure(SearchId search, const EngineError &error);

private:
    void publishState();

    State m_base = State::Stopped; // without Searching, which follows from m_search
    State m_published = State::Stopped;
    EngineError m_error{EngineError::Code::NotRunning, {}};
    EngineIdentity m_identity;
    EngineLimits m_limits;
    EngineOptions m_options;
    SearchId m_lastSearch = 0;
    SearchId m_search = 0; // current search, 0 if none
};
