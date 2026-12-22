// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/window_placement.h"

#include <QGuiApplication>
#include <QScreen>
#include <QSettings>

namespace {

constexpr QSize kDefaultSize(1360, 860);

QRect available()
{
    return QGuiApplication::primaryScreen()->availableGeometry();
}

void place(QWindow *window, QSize size)
{
    const QRect screen = available();
    size = size.boundedTo(screen.size()).expandedTo(window->minimumSize());
    QRect geometry({}, size);
    geometry.moveCenter(screen.center());
    window->setGeometry(geometry);
}

} // namespace

void WindowPlacement::restore(QWindow *window) const
{
    const QSettings settings;
    const QRect stored = settings.value("window/geometry").toRect();
    // The screen it was on may be gone.
    const QScreen *screen = QGuiApplication::screenAt(stored.center());
    if (stored.isValid() && screen && screen->availableGeometry().contains(stored.center()))
        window->setGeometry(QRect(stored.topLeft(), stored.size().expandedTo(window->minimumSize())));
    else
        place(window, stored.isValid() ? stored.size() : kDefaultSize);
    if (settings.value("window/maximized").toBool())
        window->setWindowStates(Qt::WindowMaximized);
}

void WindowPlacement::store(QWindow *window) const
{
    QSettings settings;
    const Qt::WindowStates states = window->windowStates();
    settings.setValue("window/maximized", states.testFlag(Qt::WindowMaximized));
    // Keeps the last normal size, which applies again after leaving the maximized state.
    if (states == Qt::WindowNoState)
        settings.setValue("window/geometry", window->geometry());
}

void WindowPlacement::reset(QWindow *window) const
{
    QSettings().remove("window");
    window->setWindowStates(Qt::WindowNoState);
    place(window, kDefaultSize);
}
