// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/foreground_watch.h"

#include <QGuiApplication>

ForegroundWatch::ForegroundWatch(room::TimeSource &time, QObject *parent)
    : QObject(parent), clock_(time), inFront_(QGuiApplication::applicationState() == Qt::ApplicationActive),
      since_(time.awake())
{
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
            [this](Qt::ApplicationState state) { setInFront(state == Qt::ApplicationActive); });
}

room::milliseconds ForegroundWatch::timeInBackground() const
{
    return inFront_ ? before_ : before_ + (clock_.awake() - since_);
}

void ForegroundWatch::setInFront(bool inFront)
{
    if (inFront == inFront_)
        return;
    before_ = timeInBackground();
    since_ = clock_.awake();
    times_ += inFront ? 0 : 1;
    inFront_ = inFront;
}
