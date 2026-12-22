// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/engine.h"

#include <QThread>

class StockfishRunner;

// Stockfish as a library inside the app, for iOS. Searches in its own threads.
class EmbeddedEngine final : public Engine
{
    Q_OBJECT

public:
    explicit EmbeddedEngine(const QString &networkFile, QObject *parent = nullptr);
    ~EmbeddedEngine() override;

    void start() override;

protected:
    void beginSearch(SearchId search, const Position &position, const SearchLimit &limit) override;
    void endSearch() override;

private:
    const QString m_networkFile;
    QThread m_thread;
    std::unique_ptr<StockfishRunner> m_runner;
};
