// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/window_placement.h"

#include <QGuiApplication>
#include <QRegion>
#include <QScreen>
#include <QSettings>

#include <algorithm>

namespace {

constexpr QSize kDefaultSize(1360, 860);
// The height is unknown before a window was shown for the first time.
constexpr int kTitleBar = 40;

// The main screen first
QList<QRect> screenAreas()
{
    QList<QRect> areas;
    for (const QScreen *screen : QGuiApplication::screens())
        areas << screen->availableGeometry();
    return areas;
}

QRect centered(const QSize &size, const QSize &minimum, const QRect &screen)
{
    QRect area({}, size.boundedTo(screen.size()).expandedTo(minimum));
    area.moveCenter(screen.center());
    return area;
}

} // namespace

WindowPlacement::WindowPlacement(QObject *parent) : QObject(parent)
{
    settled_.setSingleShot(true);
    settled_.setInterval(300);
}

QRect WindowPlacement::visibleArea(const QRect &stored, int titleBar, const QSize &minimum, const QList<QRect> &screens)
{
    const QRect area(stored.topLeft(), stored.size().expandedTo(minimum));
    QRegion hidden(area.adjusted(0, -titleBar, 0, 0));
    for (const QRect &screen : screens)
        hidden -= screen;
    if (hidden.isEmpty())
        return area;

    const auto overlap = [&area](const QRect &screen) {
        const QRect common = screen & area;
        return qint64(common.width()) * common.height();
    };
    const QRect screen = *std::ranges::max_element(screens, {}, overlap);
    if (overlap(screen) == 0)
        return centered(area.size(), minimum, screens.constFirst());
    const QRect space = screen.adjusted(0, titleBar, 0, 0);
    QRect moved(area.topLeft(), area.size().boundedTo(space.size()).expandedTo(minimum));
    // The title bar matters most, so left and top come last.
    moved.moveRight(std::min(moved.right(), space.right()));
    moved.moveBottom(std::min(moved.bottom(), space.bottom()));
    moved.moveLeft(std::max(moved.left(), space.left()));
    moved.moveTop(std::max(moved.top(), space.top()));
    return moved;
}

void WindowPlacement::restore(QWindow *window)
{
    const QSettings settings;
    const QRect stored = settings.value("window/geometry").toRect();
    const QList<QRect> screens = screenAreas();
    normal_ = stored.isValid() ? visibleArea(stored, settings.value("window/titleBar", kTitleBar).toInt(), window->minimumSize(), screens)
                               : centered(kDefaultSize, window->minimumSize(), screens.constFirst());
    window->setGeometry(normal_);
    Qt::WindowStates states;
    states.setFlag(Qt::WindowMaximized, settings.value("window/maximized").toBool());
    states.setFlag(Qt::WindowFullScreen, settings.value("window/fullScreen").toBool());
    if (states)
        window->setWindowStates(states);
    follow(window);
}

void WindowPlacement::follow(QWindow *window)
{
    // One by one: with MinGW, a list of signals from a library of Qt has other addresses than the library itself, and
    // connect() does not find them.
    connect(window, &QWindow::xChanged, &settled_, qOverload<>(&QTimer::start));
    connect(window, &QWindow::yChanged, &settled_, qOverload<>(&QTimer::start));
    connect(window, &QWindow::widthChanged, &settled_, qOverload<>(&QTimer::start));
    connect(window, &QWindow::heightChanged, &settled_, qOverload<>(&QTimer::start));
    connect(&settled_, &QTimer::timeout, window, [this, window] {
        if (window->windowStates() == Qt::WindowNoState)
            normal_ = window->geometry();
    });
}

void WindowPlacement::store(QWindow *window)
{
    QSettings settings;
    const Qt::WindowStates states = window->windowStates();
    settings.setValue("window/maximized", states.testFlag(Qt::WindowMaximized));
    settings.setValue("window/fullScreen", states.testFlag(Qt::WindowFullScreen));
    // Full screen has none.
    if (states == Qt::WindowNoState)
        settings.setValue("window/titleBar", window->frameMargins().top());
    // The normal size applies again after leaving the other states.
    settings.setValue("window/geometry", states == Qt::WindowNoState ? window->geometry() : normal_);
}

void WindowPlacement::reset(QWindow *window)
{
    QSettings().remove("window");
    window->setWindowStates(Qt::WindowNoState);
    normal_ = centered(kDefaultSize, window->minimumSize(), screenAreas().constFirst());
    window->setGeometry(normal_);
}

void WindowPlacement::toggleFullScreen(QWindow *window) const
{
    window->setWindowStates(window->windowStates() ^ Qt::WindowFullScreen);
}
