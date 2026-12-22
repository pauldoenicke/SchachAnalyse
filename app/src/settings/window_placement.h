// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QWindow>

// Remembers size and position of the main window on the desktop.
class WindowPlacement : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    using QObject::QObject;

    Q_INVOKABLE void restore(QWindow *window) const;
    Q_INVOKABLE void store(QWindow *window) const;
    // Back to the size and position of the first start
    Q_INVOKABLE void reset(QWindow *window) const;
};
