// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/update/engine_trial.h"

#include "engine/uci/process_channel.h"

#include <utility>

namespace {

constexpr quint64 kNodes = 50'000; // less than a second everywhere

} // namespace

EngineTrial::EngineTrial(const QString &program, const QString &version, const UciSettings &settings, QObject *parent)
    : QObject(parent), version_(version)
    , engine_(new UciEngine([program](QObject *owner) { return new ProcessChannel(program, {}, owner); }, settings, this))
{
    // Queued, because the engine is still busy with the change when it reports it.
    connect(engine_, &Engine::stateChanged, this, &EngineTrial::handleState, Qt::QueuedConnection);
    connect(engine_, &Engine::finished, this, [this](Engine::SearchId, const Analysis &analysis, const QString &bestMove) {
        conclude(bestMove.isEmpty() || analysis.variations.isEmpty() ? QStringLiteral("No move found") : QString());
    }, Qt::QueuedConnection);
    engine_->start();
}

EngineTrial::~EngineTrial()
{
    engine_->disconnect(this);
    // What takes longer moves to the parent, so that nobody has to wait here.
    engine_->setParent(parent());
    engine_->discard();
}

void EngineTrial::handleState(Engine::State state)
{
    if (state == Engine::State::Failed) {
        conclude(QStringLiteral("Error %1: %2").arg(static_cast<int>(engine_->error().code)).arg(engine_->error().details));
    } else if (state == Engine::State::Ready && !concluded_) {
        const EngineIdentity identity = engine_->identity();
        if (identity.name != u"Stockfish" || identity.version != version_)
            conclude(QStringLiteral("Unexpected engine: %1 %2").arg(identity.name, identity.version));
        else
            engine_->analyze({}, {.nodes = kNodes});
    }
}

void EngineTrial::conclude(const QString &problem)
{
    if (std::exchange(concluded_, true))
        return;
    if (problem.isEmpty())
        emit passed();
    else
        emit failed(problem);
}
