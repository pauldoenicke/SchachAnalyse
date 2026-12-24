// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/file_open_listener.h"

#include "load/game_loader.h"

#include <QCoreApplication>
#include <QFileOpenEvent>

FileOpenListener::FileOpenListener(GameLoader *loader) : QObject(loader), loader_(loader)
{
    QCoreApplication::instance()->installEventFilter(this);
}

bool FileOpenListener::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::FileOpen)
        return QObject::eventFilter(watched, event);
    loader_->loadFile(static_cast<QFileOpenEvent *>(event)->url());
    return true;
}
