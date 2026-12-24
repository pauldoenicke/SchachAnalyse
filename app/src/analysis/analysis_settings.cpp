// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/analysis_settings.h"

#include "analysis/analysis_level.h"

#include <QLocale>
#include <QSettings>

#include <algorithm>

namespace {

const auto kEngineKey = QStringLiteral("analysis/engine");

// The next smaller choice, so that the user interface can always show which one applies.
int nearest(const QList<int> &choices, int value)
{
    const auto above = std::ranges::upper_bound(choices, value);
    return above == choices.begin() ? *above : *std::prev(above);
}

} // namespace

AnalysisSettings::Values::Values()
    : threads(defaultEngineOptions().threads), memory(defaultEngineOptions().hashMb)
{
}

AnalysisSettings::AnalysisSettings(QObject *parent) : QObject(parent)
{
    const QSettings settings;
    Values values;
    values.showsBar = settings.value("analysis/bar", values.showsBar).toBool();
    values.lineCount = settings.value("analysis/lines", values.lineCount).toInt();
    values.onlyOwnMistakes = settings.value("analysis/onlyOwnMistakes", values.onlyOwnMistakes).toBool();
    values.threads = settings.value("analysis/threads", values.threads).toInt();
    values.memory = settings.value("analysis/memory", values.memory).toInt();
    apply(values);
    engine_ = chooseVariant(provider_.variants, settings.value(kEngineKey).toString()).id;
}

void AnalysisSettings::setProvider(EngineProvider provider)
{
    provider_ = std::move(provider);
    const QString stored = QSettings().value(kEngineKey).toString();
    const EngineVariant variant = chooseVariant(provider_.variants, stored);
    engine_ = variant.id;
    if (!stored.isEmpty() && stored != engine_ && !variant.version.isEmpty()) {
        QSettings().setValue(kEngineKey, engine_);
        explainMissing(stored);
    }
}

void AnalysisSettings::setEngine(const QString &id)
{
    if (id == engine_ || locked_)
        return;
    engine_ = id;
    QSettings().setValue(kEngineKey, id);
    emit engineChanged();
}

void AnalysisSettings::setVariants(const QList<EngineVariant> &variants)
{
    provider_.variants = variants;
    if (!hasVariant(engine_)) {
        explainMissing(engine_);
        setEngine(variants.constFirst().id);
    }
    emit enginesChanged();
}

bool AnalysisSettings::hasVariant(const QString &id) const
{
    return std::ranges::find(provider_.variants, id, &EngineVariant::id) != provider_.variants.cend();
}

bool AnalysisSettings::fallBack()
{
    const EngineVariant bundled = provider_.variants.constFirst();
    const QString broken = chooseVariant(provider_.variants, engine_).version;
    if (engine_ == bundled.id || broken.isEmpty() || locked_)
        return false;
    setNotice(tr("Stockfish %1 lässt sich nicht mehr starten. SchachAnalyse verwendet jetzt das mitgelieferte Stockfish %2. "
                 "Entferne Stockfish %1 in den Einstellungen und lade es bei Bedarf neu.")
                  .arg(broken, bundled.version));
    setEngine(bundled.id);
    return true;
}

void AnalysisSettings::explainMissing(const QString &version)
{
    setNotice(tr("Stockfish %1 ist nicht mehr installiert. SchachAnalyse verwendet jetzt das mitgelieferte Stockfish %2.")
                  .arg(version, provider_.variants.constFirst().version));
}

void AnalysisSettings::setNotice(const QString &notice)
{
    if (notice == notice_)
        return;
    notice_ = notice;
    emit noticeChanged();
}

int AnalysisSettings::gameEngines() const
{
    return ::gameEngines({.threads = values_.threads, .hashMb = values_.memory});
}

QList<int> AnalysisSettings::lineCounts() const
{
    const OptionRange range = provider_.limits.multiPv;
    QList<int> counts;
    for (int count = range.minimum; count <= range.maximum; ++count)
        counts << count;
    return counts;
}

QList<int> AnalysisSettings::threadChoices() const
{
    const OptionRange range = provider_.limits.threads;
    QList<int> choices;
    for (const int threads : {1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64}) {
        if (threads <= range.maximum)
            choices << threads;
    }
    return choices;
}

QList<int> AnalysisSettings::memoryChoices() const
{
    const OptionRange range = provider_.limits.hashMb;
    QList<int> choices;
    for (int megabytes = range.minimum; megabytes <= range.maximum; megabytes *= 2)
        choices << megabytes;
    return choices;
}

QList<EngineChoice> AnalysisSettings::engines() const
{
    QList<EngineChoice> choices;
    for (const EngineVariant &variant : provider_.variants) {
        if (!variant.version.isEmpty()) {
            const bool bundled = variant.id == provider_.variants.constFirst().id;
            choices.append({variant.id, (bundled ? tr("Stockfish %1, mitgeliefert") : tr("Stockfish %1")).arg(variant.version)});
            continue;
        }
        const QString name = variant.id == QLatin1String("lite") ? tr("Kompakt") : tr("Vollständig, spielt stärker");
        choices.append({variant.id,
                        variant.downloadSize > 0
                            //: Name of a Stockfish and the size of its download
                            ? tr("%1 (Download %2)").arg(name, QLocale(QLocale::German).formattedDataSize(
                                  variant.downloadSize, variant.downloadSize < 10'000'000 ? 1 : 0, QLocale::DataSizeSIFormat))
                            : name});
    }
    return choices;
}

void AnalysisSettings::reset()
{
    apply({});
    setEngine(provider_.variants.constFirst().id);
}

void AnalysisSettings::apply(Values values)
{
    values.lineCount = nearest(lineCounts(), values.lineCount);
    values.threads = nearest(threadChoices(), values.threads);
    values.memory = nearest(memoryChoices(), values.memory);
    if (values == values_)
        return;
    values_ = values;
    QSettings settings;
    settings.setValue("analysis/bar", values.showsBar);
    settings.setValue("analysis/lines", values.lineCount);
    settings.setValue("analysis/onlyOwnMistakes", values.onlyOwnMistakes);
    settings.setValue("analysis/threads", values.threads);
    settings.setValue("analysis/memory", values.memory);
    emit changed();
}
