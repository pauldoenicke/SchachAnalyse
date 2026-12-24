// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/uci/uci_engine.h"

#include <memory>

// Starts a program that has just been downloaded: is it the expected version of Stockfish, and does it find a move?
// Deleting the object ends the program without waiting for it.
class EngineTrial : public QObject
{
    Q_OBJECT

public:
    EngineTrial(const QString &program, const QString &version, const UciSettings &settings, QObject *parent = nullptr);
    ~EngineTrial() override;

signals:
    // Exactly one of them, after the constructor has returned
    void passed();
    void failed(const QString &details);

private:
    void handleState(Engine::State state);
    void conclude(const QString &problem);

    const QString version_;
    UciEngine *engine_;
    bool concluded_ = false;
};
