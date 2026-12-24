// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/engine.h"

#include <QByteArray>
#include <QHash>
#include <QString>

#include <optional>

// Results of finished searches, in memory and in one file. Once the file gets too large, the older half of the
// results is dropped. Errors are not reported: whatever cannot be read is simply searched again.
class AnalysisCache
{
public:
    // The file is only read once it is needed. Without one, the results only stay
    // in memory.
    AnalysisCache(const QString &file, qint64 maxBytes);

    // Results of another version, limit or number of variations are different entries. Threads and hash are not
    // part of it: they are always the same for a number of nodes, and otherwise only decide how soon the depth is
    // reached. Results that did not reach it do not belong here.
    static QByteArray key(const EngineIdentity &engine, const SearchLimit &limit, int multiPv, const Position &position);

    std::optional<Analysis> find(const QByteArray &key);
    void store(const QByteArray &key, const Analysis &analysis);

private:
    void load(); // only the first time
    void insert(const QByteArray &key, const QByteArray &content);
    void dropOlderHalf();
    void rewrite() const;

    QString file_;
    bool loaded_ = false;
    qint64 maxBytes_;
    qint64 bytes_ = 0;
    QHash<QByteArray, QByteArray> entries_;
    QList<QByteArray> order_; // oldest first
};
