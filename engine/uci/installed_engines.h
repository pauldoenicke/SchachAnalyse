// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

// Versions of Stockfish that the user has added to the bundled one. Each has a folder of its own, named after the
// version, with the program and its license text. Only complete versions get such a name.

// In the data of the app, next to whatever else the user has added.
QString installedEnginesFolder();

// Whether the text has the form of a version, such as "20" or "17.1". Nothing else ever becomes part of a path.
bool isEngineVersion(const QString &text);

// Newest first
QStringList installedEngineVersions();

// Names of the two files in the folder of a version
QString engineProgramName();
QString engineLicenseName();

QString installedEngineProgram(const QString &version);
QString installedEngineLicense(const QString &version);
