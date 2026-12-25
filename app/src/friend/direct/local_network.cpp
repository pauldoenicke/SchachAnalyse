// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/direct/local_network.h"

#include <QtGlobal>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniObject>
#endif

void askForLocalNetwork()
{
#ifdef Q_OS_ANDROID
    // packaging/android/src/io/github/pauldoenicke/owlmate/OwlMateActivity.java
    const QJniObject activity = QNativeInterface::QAndroidApplication::context();
    activity.callMethod<void>("askForLocalNetwork");
#endif
}
