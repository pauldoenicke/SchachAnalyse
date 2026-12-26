// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/file_open_listener.h"

#include "load/file_content.h"
#include "load/game_loader.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileOpenEvent>
#include <QStandardPaths>

#include <algorithm>
#include <utility>

FileOpenListener::FileOpenListener(GameLoader *loader, const QStringList &inboxes)
    : QObject(loader), loader_(loader), inboxes_(inboxes)
{
    QCoreApplication::instance()->installEventFilter(this);
}

QStringList FileOpenListener::systemInboxes()
{
#ifdef Q_OS_IOS
    // The second one begins with the identifier of the app. Whoever installs it without the App Store may get another one.
    return {QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + QStringLiteral("/Inbox"),
            QDir::tempPath() + QStringLiteral("/*-Inbox")};
#else
    return {};
#endif
}

void FileOpenListener::start()
{
    started_ = true;
    for (const QUrl &file : std::exchange(waiting_, {}))
        open(file);
}

bool FileOpenListener::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::FileOpen)
        return QObject::eventFilter(watched, event);
    const QUrl file = static_cast<QFileOpenEvent *>(event)->url();
    if (started_)
        open(file);
    else
        waiting_ << file;
    return true;
}

void FileOpenListener::open(const QUrl &file)
{
    const QFileInfo folder(QFileInfo(file.toLocalFile()).canonicalPath());
    const bool isCopy = file.isLocalFile() && std::ranges::any_of(inboxes_, [&folder](const QString &inbox) {
        const QFileInfo expected(inbox);
        return QDir::match(expected.fileName(), folder.fileName()) && folder.path() == expected.dir().canonicalPath();
    });
    if (!isCopy) {
        loader_->loadFile(file);
        return;
    }
    // The game must not count as saved in a file that is just being deleted, so only the name stays. During a game
    // against a friend, the copy is deleted without anybody reading it.
    const int number = loader_->awaitFile();
    const std::optional<QByteArray> content = number ? readFile(file) : std::nullopt;
    QFile::remove(file.toLocalFile());
    loader_->finishFile(number, file.fileName(), content);
}
