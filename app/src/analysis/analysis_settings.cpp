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
    engine_ = chooseVariant(provider_.variants, QSettings().value(kEngineKey).toString()).id;
}

void AnalysisSettings::setEngine(const QString &id)
{
    if (id == engine_)
        return;
    engine_ = id;
    QSettings().setValue(kEngineKey, id);
    emit engineChanged();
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
