// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>

#include <optional>

// An official release of Stockfish and its file for this system.
struct Release {
    QString version; // "20"
    qint64 size = 0; // of the file in bytes, 0 if there is none for this system
    QByteArray sha256 = {}; // of the file, empty if GitHub does not tell it

    // Whether it can be downloaded and verified
    bool isComplete() const { return size > 0 && sha256.size() == 32; }

    bool operator==(const Release &) const = default;
};

// Name of the file for this system without its extension. The program in it has the same name.
QString releaseFileName();
// Windows gets a ZIP file, all others get tar.gz.
QString releaseFileExtension();

// The newest of the listed releases. Drafts, previews and tags with an unknown form do not count. Empty if the
// text is not a list of releases.
std::optional<Release> newestRelease(const QByteArray &json, const QString &file);

bool isNewer(const QString &version, const QString &than);

// Pages of the project about a version
QUrl releaseNotes(const QString &version);
QUrl releaseSource(const QString &version);
QUrl releaseLicense(const QString &version);
