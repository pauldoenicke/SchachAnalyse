// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/analysis_cache.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

namespace {

constexpr quint32 kFormat = 0x53430002; // increase after changes to the format
constexpr auto kStreamVersion = QDataStream::Qt_6_5;
constexpr qsizetype kKeySize = 16;

QByteArray toRecord(const QByteArray &key, const QByteArray &content)
{
    QByteArray record;
    QDataStream out(&record, QIODevice::WriteOnly);
    out.setVersion(kStreamVersion);
    out << key << content << qChecksum(key + content);
    return record;
}

QByteArray fileHeader()
{
    QByteArray header;
    QDataStream out(&header, QIODevice::WriteOnly);
    out << kFormat;
    return header;
}

QByteArray toContent(const Analysis &analysis)
{
    QByteArray content;
    QDataStream out(&content, QIODevice::WriteOnly);
    out.setVersion(kStreamVersion);
    out << qint32(analysis.depth) << qint32(analysis.selectiveDepth) << analysis.nodes << analysis.nodesPerSecond
        << qint32(analysis.variations.size());
    for (const Variation &variation : analysis.variations) {
        const Mate *mate = std::get_if<Mate>(&variation.score);
        const int value = mate ? mate->moves : std::get<Centipawns>(variation.score).value;
        out << bool(mate) << qint32(value) << bool(mate && mate->byWhite) << variation.moves.join(u' ').toLatin1();
    }
    return content;
}

std::optional<Analysis> fromContent(const QByteArray &content)
{
    QDataStream in(content);
    in.setVersion(kStreamVersion);
    Analysis analysis;
    qint32 depth = 0;
    qint32 selectiveDepth = 0;
    qint32 count = 0;
    in >> depth >> selectiveDepth >> analysis.nodes >> analysis.nodesPerSecond >> count;
    analysis.depth = depth;
    analysis.selectiveDepth = selectiveDepth;
    for (qint32 i = 0; i < count && in.status() == QDataStream::Ok; ++i) {
        bool isMate = false;
        qint32 value = 0;
        bool byWhite = false;
        QByteArray moves;
        in >> isMate >> value >> byWhite >> moves;
        const Score score = isMate ? Score(Mate{value, byWhite}) : Score(Centipawns{value});
        analysis.variations.append({score, QString::fromLatin1(moves).split(u' ', Qt::SkipEmptyParts)});
    }
    if (in.status() != QDataStream::Ok || analysis.variations.isEmpty())
        return std::nullopt;
    return analysis;
}

} // namespace

AnalysisCache::AnalysisCache(const QString &file, qint64 maxBytes) : file_(file), maxBytes_(maxBytes) { }

QByteArray AnalysisCache::key(const EngineIdentity &engine, const SearchLimit &limit, int multiPv, const Position &position)
{
    const QStringList parts{
        engine.name,
        engine.version,
        limit.depth ? QString::number(*limit.depth) : QString(),
        limit.time ? QString::number(limit.time->count()) : QString(),
        limit.nodes ? QString::number(*limit.nodes) : QString(),
        QString::number(multiPv),
        position.fen,
        position.moves.join(u' '),
    };
    return QCryptographicHash::hash(parts.join(u'\n').toUtf8(), QCryptographicHash::Sha256).first(kKeySize);
}

std::optional<Analysis> AnalysisCache::find(const QByteArray &key)
{
    load();
    const auto found = entries_.constFind(key);
    return found == entries_.cend() ? std::nullopt : fromContent(*found);
}

void AnalysisCache::store(const QByteArray &key, const Analysis &analysis)
{
    load();
    if (entries_.contains(key))
        return;
    const QByteArray content = toContent(analysis);
    insert(key, content);
    if (bytes_ > maxBytes_) {
        dropOlderHalf();
        rewrite();
        return;
    }
    if (file_.isEmpty() || !QDir().mkpath(QFileInfo(file_).path()))
        return;
    QFile file(file_);
    if (file.open(QIODevice::WriteOnly | QIODevice::Append))
        file.write(file.size() == 0 ? fileHeader() + toRecord(key, content) : toRecord(key, content));
}

void AnalysisCache::load()
{
    if (loaded_ || file_.isEmpty())
        return;
    loaded_ = true;
    QFile file(file_);
    if (!file.open(QIODevice::ReadOnly))
        return;
    // Another program may have written it.
    if (file.size() > 2 * maxBytes_) {
        file.close();
        QFile::remove(file_);
        return;
    }
    const QByteArray data = file.readAll();
    file.close();

    QDataStream in(data);
    in.setVersion(kStreamVersion);
    quint32 format = 0;
    in >> format;
    bool damaged = format != kFormat;
    while (!damaged && !in.atEnd()) {
        QByteArray key;
        QByteArray content;
        quint16 checksum = 0;
        in >> key >> content >> checksum;
        damaged = in.status() != QDataStream::Ok || key.size() != kKeySize || checksum != qChecksum(key + content);
        if (!damaged && !entries_.contains(key))
            insert(key, content);
    }
    const bool tooLarge = bytes_ > maxBytes_;
    if (tooLarge)
        dropOlderHalf();
    // Otherwise everything appended after the damage would be lost as well.
    if (damaged || tooLarge)
        rewrite();
}

void AnalysisCache::insert(const QByteArray &key, const QByteArray &content)
{
    entries_.insert(key, content);
    order_.append(key);
    bytes_ += toRecord(key, content).size();
}

void AnalysisCache::dropOlderHalf()
{
    while (bytes_ > maxBytes_ / 2 && !order_.isEmpty()) {
        const QByteArray key = order_.takeFirst();
        bytes_ -= toRecord(key, entries_.take(key)).size();
    }
}

void AnalysisCache::rewrite() const
{
    if (file_.isEmpty())
        return;
    QSaveFile file(file_);
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(fileHeader());
    for (const QByteArray &key : order_)
        file.write(toRecord(key, entries_.value(key)));
    file.commit();
}
