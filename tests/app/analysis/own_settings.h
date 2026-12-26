// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QCoreApplication>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

// Settings and data for tests without a window, apart from those of the user. Create it before anything else reads
// the settings.
class OwnSettings
{
public:
    OwnSettings()
    {
        QStandardPaths::setTestModeEnabled(true);
        // Without a name, Windows does not store anything and does not report it either. Linux does store it.
        QCoreApplication::setOrganizationName(QStringLiteral("OwlMate tests"));
        // In a file, because Windows and macOS would otherwise use the registry and the preferences of the user.
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, folder_.path());
    }

    static void clear()
    {
        QSettings settings;
        settings.clear();
        QCOMPARE(settings.status(), QSettings::NoError);
    }

private:
    QTemporaryDir folder_;
};
