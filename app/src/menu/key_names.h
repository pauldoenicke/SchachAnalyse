// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVariant>

// Shortcuts as they are printed on the keyboard, for example Strg+O.
class KeyNames : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    using QObject::QObject;

    // keys: StandardKey or text, as in Action.shortcut
    Q_INVOKABLE QString text(const QVariant &keys) const;
    // Name of a menu entry as it is shown. In the name itself, & marks the letter for Alt and && stands for &.
    Q_INVOKABLE QString withoutMark(const QString &name) const;
};
