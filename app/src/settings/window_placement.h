// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QObject>
#include <QQmlEngine>
#include <QRect>
#include <QTimer>
#include <QWindow>

// Remembers size, position and state of the main window on the desktop.
class WindowPlacement : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit WindowPlacement(QObject *parent = nullptr);

    Q_INVOKABLE void restore(QWindow *window);
    Q_INVOKABLE void store(QWindow *window);
    // Back to the size and position of the first start
    Q_INVOKABLE void reset(QWindow *window);
    // A maximized window is maximized again afterwards.
    Q_INVOKABLE void toggleFullScreen(QWindow *window) const;

    // The stored area as it is if the screens still show all of it and the title bar above it. Otherwise it is moved
    // and, if necessary, made smaller.
    static QRect visibleArea(const QRect &stored, int titleBar, const QSize &minimum, const QList<QRect> &screens);

private:
    void follow(QWindow *window);

    // Neither maximized nor full screen. Reported with a delay, because systems change the size before the state.
    QRect normal_;
    QTimer settled_;
};
