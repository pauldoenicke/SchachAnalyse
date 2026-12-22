// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/appearance.h"

#include "settings/contrast.h"
#include "settings/theme_catalog.h"

#include <QGuiApplication>
#include <QSettings>
#include <QStyleHints>

#include <algorithm>

namespace {

// Settings from another version may name a theme that does not exist.
const AppTheme &findTheme(const QString &id)
{
    const auto &themes = themeCatalog();
    const auto found = std::ranges::find(themes, id, &AppTheme::id);
    return found == themes.end() ? themes.constFirst() : *found;
}

// Also changes title bars and dialogs of the system, where it supports that.
void passToSystem(Appearance::ColorMode mode)
{
    QStyleHints *hints = QGuiApplication::styleHints();
    if (mode == Appearance::System)
        hints->unsetColorScheme();
    else
        hints->setColorScheme(mode == Appearance::Dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
}

} // namespace

Appearance::Appearance(QObject *parent) : QObject(parent)
{
    setTheme(values_, themeCatalog().constFirst());
    load();
    passToSystem(values_.colorMode);
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &Appearance::changed);
}

bool Appearance::isDark() const
{
    if (values_.colorMode == System)
        return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    return values_.colorMode == Dark;
}

const AppTheme &Appearance::theme() const
{
    return findTheme(values_.theme);
}

bool Appearance::isCustomized() const
{
    Values unchanged = values_;
    setTheme(unchanged, theme());
    return unchanged != values_;
}

const QList<AppTheme> &Appearance::themes() const
{
    return themeCatalog();
}

void Appearance::setTheme(Values &values, const AppTheme &theme)
{
    values.theme = theme.id;
    values.lightSquares = theme.lightSquares;
    values.darkSquares = theme.darkSquares;
    values.accent = theme.accent;
    values.pieceSet = theme.pieceSet;
}

void Appearance::applyTheme(const QString &id)
{
    Values values = values_;
    setTheme(values, findTheme(id));
    apply(values);
}

void Appearance::reset()
{
    Values values;
    setTheme(values, themeCatalog().constFirst());
    apply(values);
}

QColor Appearance::inkOn(const QColor &background) const
{
    return readableInk(background);
}

QColor Appearance::withContrast(const QColor &color, const QColor &background, double minimum) const
{
    return ::withContrast(color, background, minimum);
}

void Appearance::apply(const Values &values)
{
    if (values == values_)
        return;
    const bool newMode = values.colorMode != values_.colorMode;
    values_ = values;
    store();
    if (newMode)
        passToSystem(values_.colorMode);
    emit changed();
}

void Appearance::load()
{
    const QSettings settings;
    const auto read = [&settings](const char *key, auto &value) {
        const QVariant stored = settings.value(QLatin1String("appearance/") + QLatin1String(key));
        using T = std::remove_reference_t<decltype(value)>;
        if constexpr (std::is_same_v<T, QColor>) {
            if (const QColor color(stored.toString()); color.isValid())
                value = color;
        } else if (stored.isValid() && stored.canConvert<T>()) {
            value = stored.value<T>();
        }
    };
    int mode = values_.colorMode;
    read("colorMode", mode);
    values_.colorMode = static_cast<ColorMode>(std::clamp<int>(mode, System, Dark));
    QString theme;
    read("theme", theme);
    // Missing in settings from before there were themes. Their colors then count as customized.
    setTheme(values_, findTheme(theme));
    read("lightSquares", values_.lightSquares);
    read("darkSquares", values_.darkSquares);
    read("accent", values_.accent);
    read("pieceSet", values_.pieceSet);
    read("coordinates", values_.coordinates);
    read("textSize", values_.textSize);
    values_.textSize = std::clamp(values_.textSize, 100, 200);
}

void Appearance::store() const
{
    QSettings settings;
    settings.beginGroup("appearance");
    settings.setValue("colorMode", static_cast<int>(values_.colorMode));
    settings.setValue("theme", values_.theme);
    settings.setValue("lightSquares", values_.lightSquares.name());
    settings.setValue("darkSquares", values_.darkSquares.name());
    settings.setValue("accent", values_.accent.name());
    settings.setValue("pieceSet", values_.pieceSet);
    settings.setValue("coordinates", values_.coordinates);
    settings.setValue("textSize", values_.textSize);
}
