// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QColor>

// Contrast from 1 to 21 as defined by WCAG 2.
double contrast(const QColor &a, const QColor &b);

// Dark or light text, whichever is easier to read on the background.
QColor readableInk(const QColor &background);

// share: 0 for the first color to 1 for the second one
QColor mixed(const QColor &a, const QColor &b, double share);

// The color itself, or a darker or lighter shade of it that reaches the contrast to the background.
QColor withContrast(const QColor &color, const QColor &background, double minimum);
