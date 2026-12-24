// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/webrtc/web_rtc_settings.h"

#include <QObject>
#include <QQmlEngine>

// The server that tells the app its public address, as the user has chosen it. Counts for the next room.
class StunSetting : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // For example stun.example.org or stun.example.org:3478, empty to use none
    Q_PROPERTY(QString server READ server NOTIFY changed FINAL)
    Q_PROPERTY(QString standard READ standard CONSTANT FINAL)

public:
    using QObject::QObject;

    static connections::WebRtcSettings stored();

    QString server() const;
    QString standard() const;

    // Why this cannot be the name of a server. Empty if it can.
    Q_INVOKABLE QString problem(const QString &server) const;
    // Only without such a problem
    Q_INVOKABLE void setServer(const QString &server);
    Q_INVOKABLE void reset();

signals:
    void changed();
};
