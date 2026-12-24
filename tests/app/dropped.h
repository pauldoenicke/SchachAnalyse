// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDropEvent>
#include <QMimeData>
#include <QQuickWindow>

// Something that is dragged over the middle of a window
class Dropped
{
public:
    Dropped(QQuickWindow *window, const QList<QUrl> &urls, const QString &text = {}) : window_(window)
    {
        if (!urls.isEmpty())
            data_.setUrls(urls);
        if (!text.isEmpty())
            data_.setText(text);
    }

    // Returns whether the system shows that it can be dropped.
    bool enter()
    {
        QDragEnterEvent enter(center(), Qt::CopyAction, &data_, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(window_, &enter);
        QDragMoveEvent move(center(), Qt::CopyAction, &data_, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(window_, &move);
        return enter.isAccepted() && enter.dropAction() == Qt::CopyAction && move.dropAction() == Qt::CopyAction;
    }
    void leave()
    {
        QDragLeaveEvent leave;
        QCoreApplication::sendEvent(window_, &leave);
    }
    void drop()
    {
        QDropEvent drop(center(), Qt::CopyAction, &data_, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(window_, &drop);
    }

private:
    QPointF center() const { return {window_->width() / 2.0, window_->height() / 2.0}; }

    QQuickWindow *window_;
    QMimeData data_;
};
