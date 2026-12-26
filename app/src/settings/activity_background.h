// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class QQuickWindow;

// Gives the area of Android behind the window the color of the window. Android draws light or dark buttons for its
// navigation depending on it, whatever the app asks for.
void matchActivityBackground(QQuickWindow *window);
