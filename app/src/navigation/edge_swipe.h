// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QQmlEngine>
#include <QQuickWindow>

class QTouchEvent;

// The iPhone has no way back of the system, so a swipe from the left edge does what the back gesture of Android does.
//
// Everything in the window gets the touches as always. Only once a finger has clearly moved to the right does the
// swipe take them over, and then nothing else happens, no button is clicked and nothing scrolls. A drag up or down, or
// one that begins on an item with the property ownsSideDrags, such as the board, is never a swipe.
class EdgeSwipe : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickWindow *window READ window WRITE setWindow NOTIFY windowChanged FINAL)
    Q_PROPERTY(bool enabled READ isEnabled WRITE setEnabled NOTIFY enabledChanged FINAL)
    // Something lies over the whole window, so nothing below it can be dragged.
    Q_PROPERTY(bool overlaid MEMBER overlaid_ NOTIFY overlaidChanged FINAL)

public:
    using QObject::QObject;

    QQuickWindow *window() const { return window_; }
    void setWindow(QQuickWindow *window);
    bool isEnabled() const { return enabled_; }
    void setEnabled(bool enabled);

signals:
    // A finger is at the edge. This comes before anything else in the window knows about it.
    void began();
    // The finger was lifted, far enough from the edge.
    void swiped();
    void windowChanged();
    void enabledChanged();
    void overlaidChanged();

protected:
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    enum class State { Idle, Watching, Swiping };

    void begin(const QTouchEvent &event);
    void decide(const QTouchEvent &event);

    QPointer<QQuickWindow> window_;
    bool enabled_ = false;
    bool overlaid_ = false;
    State state_ = State::Idle;
    QPointF start_;
};
