// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QObject>
#include <QUrl>

class GameLoader;

// Opens files that the system hands to the running app. Only macOS and iOS do that, for example after a double click
// or with "Open with". Linux and Windows start the app once more with the file as argument, Android has intents.
class FileOpenListener : public QObject
{
public:
    // Create it before the window: iOS hands over the file that starts the app while the window is still being made.
    explicit FileOpenListener(GameLoader *loader, const QStringList &inboxes = systemInboxes());

    // The window is there and can show what the loader reports.
    void start();

    // Folders in which iOS puts a copy of the file for the app. Nobody else ever deletes it. Empty on other systems
    // The last part of a path may contain *.
    static QStringList systemInboxes();

    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void open(const QUrl &file);

    GameLoader *loader_;
    const QStringList inboxes_;
    QList<QUrl> waiting_;
    bool started_ = false;
};
