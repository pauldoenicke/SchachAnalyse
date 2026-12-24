// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QQmlEngine>
#include <QString>

// One step on the way into a room. The way itself knows which ones there are, the page only shows them.
class RoomStep
{
    Q_GADGET
    QML_VALUE_TYPE(roomStep)
    Q_PROPERTY(RoomStep::Kind kind MEMBER kind FINAL)
    Q_PROPERTY(QString text MEMBER text FINAL)
    Q_PROPERTY(QString label MEMBER label FINAL)
    Q_PROPERTY(QString action MEMBER action FINAL)

public:
    enum Kind {
        Read, // Somebody else does it, or it happens by itself.
        PassOn, // RoomWay::outgoing() with a button to copy it. label is its name for screen readers, action the button.
        Enter, // A field for RoomWay::enter(). label says what belongs there.
    };
    Q_ENUM(Kind)

    Kind kind = Read;
    QString text;
    QString label = {};
    QString action = {};

    bool operator==(const RoomStep &) const = default;
};

// The names of the kinds for QML
namespace RoomStepForeign {
Q_NAMESPACE
QML_FOREIGN_NAMESPACE(RoomStep)
QML_NAMED_ELEMENT(RoomStep)
} // namespace RoomStepForeign
