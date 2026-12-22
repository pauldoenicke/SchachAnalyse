// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class QSvgRenderer;

// How much the painter has to do for the drawing: length of all lines in pixels at the size of a large square,
// outlines count more than areas. A typical piece has less than 100,000.
double drawingEffort(QSvgRenderer &svg);
