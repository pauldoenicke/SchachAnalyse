// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/uci/installed_engines.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QVersionNumber>

#include <algorithm>

QString installedEnginesFolder()
{
    // Local, because Windows would otherwise copy the programs between the computers of a company.
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/stockfish");
}

bool isEngineVersion(const QString &text)
{
    static const QRegularExpression form(
        QRegularExpression::anchoredPattern(QStringLiteral("[1-9][0-9]{0,3}(\\.[0-9]{1,3}){0,2}")));
    return form.match(text).hasMatch();
}

QStringList installedEngineVersions()
{
    QStringList versions = QDir(installedEnginesFolder()).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    versions.removeIf([](const QString &version) {
        return !isEngineVersion(version) || !QFileInfo(installedEngineProgram(version)).isExecutable();
    });
    std::ranges::sort(versions, std::ranges::greater(),
                      [](const QString &version) { return QVersionNumber::fromString(version); });
    return versions;
}

QString engineProgramName()
{
#ifdef Q_OS_WIN
    return QStringLiteral("stockfish.exe");
#else
    return QStringLiteral("stockfish");
#endif
}

QString engineLicenseName()
{
    return QStringLiteral("Copying.txt");
}

QString installedEngineProgram(const QString &version)
{
    return QStringLiteral("%1/%2/%3").arg(installedEnginesFolder(), version, engineProgramName());
}

QString installedEngineLicense(const QString &version)
{
    return QStringLiteral("%1/%2/%3").arg(installedEnginesFolder(), version, engineLicenseName());
}
