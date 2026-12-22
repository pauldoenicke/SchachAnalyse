// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>

// Is the drawing harmless to display? Drawings can come from strangers. Qt Svg would load local files that they
// refer to, and a few copies of copies would keep it busy for minutes.
bool isHarmlessSvg(const QByteArray &data);
