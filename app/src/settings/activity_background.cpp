// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/activity_background.h"

#include <QCoreApplication>
#include <QJniObject>
#include <QQuickWindow>

void matchActivityBackground(QQuickWindow *window)
{
    const auto match = [window] {
        const QJniObject activity = QNativeInterface::QAndroidApplication::context();
        activity.callMethod<void>("setBackground", jint(window->color().rgba()));
    };
    QObject::connect(window, &QQuickWindow::colorChanged, window, match);
    match();
}
