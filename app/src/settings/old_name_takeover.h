// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QVariant>

#include <functional>
#include <memory>
#include <utility>
#include <vector>

class QSettings;

// Until December 2026, the app was called SchachAnalyse and stored everything under that name. This takes it over
// once: settings, imported pieces, games against a friend, installed Stockfish versions and caches. Has to run before
// anything reads a setting. Does nothing on phones and in the browser.
//
// It copies, so an abort loses nothing, and the next start continues. The old app may be running meanwhile and stays
// usable. Only the seat in an interrupted game moves, because nobody may hold it twice.
class OldNameTakeover
{
public:
    // beforeStep runs before every change. A test can abort there.
    explicit OldNameTakeover(std::function<void()> beforeStep = {});
    ~OldNameTakeover();

    void run();

private:
    struct Places
    {
        Places(); // of the app with its current name

        // Whether the user would miss anything. Caches do not count.
        bool isEmpty() const;

        std::unique_ptr<QSettings> settings;
        QString data; // may follow the user to other computers
        QString localData;
        QString cache; // inside localData on Windows
    };

    static Places oldPlaces();

    void takeFiles() const;
    void takeSettings();
    void takeSeat() const;

    // Nothing is overwritten, and an incomplete copy never has the final name.
    void copy(const QString &from, const QString &to) const;
    void copyFiles(const QString &fromFolder, const QString &toFolder) const;

    // Lets addresses of files and folders lead to the copies.
    QVariant moved(const QVariant &value) const;
    QString movedPath(const QString &path) const;

    const std::function<void()> beforeStep_;
    const Places old_;
    const Places new_;
    std::vector<std::pair<QString, QString>> folders_; // old and new ones
};
