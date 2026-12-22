// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/contrast.h"

#include <algorithm>
#include <cmath>

namespace {

double luminance(const QColor &color)
{
    const auto linear = [](double value) {
        return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) + 0.0722 * linear(color.blueF());
}

} // namespace

double contrast(const QColor &a, const QColor &b)
{
    const double first = luminance(a) + 0.05;
    const double second = luminance(b) + 0.05;
    return std::max(first, second) / std::min(first, second);
}

QColor mixed(const QColor &a, const QColor &b, double share)
{
    const auto mix = [share](float x, float y) { return static_cast<float>(x + (y - x) * share); };
    return QColor::fromRgbF(mix(a.redF(), b.redF()), mix(a.greenF(), b.greenF()), mix(a.blueF(), b.blueF()));
}

QColor readableInk(const QColor &background)
{
    const QColor dark(0x10, 0x18, 0x0a);
    return contrast(dark, background) >= contrast(Qt::white, background) ? dark : QColor(Qt::white);
}

QColor withContrast(const QColor &color, const QColor &background, double minimum)
{
    const QColor ink = readableInk(background);
    QColor result = color;
    for (int step = 1; step <= 20 && contrast(result, background) < minimum; ++step)
        result = mixed(color, ink, step / 20.0);
    return result;
}
