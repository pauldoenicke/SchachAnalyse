// SPDX-License-Identifier: GPL-3.0-or-later
#include "navigation/edge_swipe.h"

#include <QCoreApplication>
#include <QQuickItem>
#include <QTouchEvent>

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

constexpr double kEdge = 20; // About as wide as in other apps on the iPhone
constexpr double kDecision = 14; // More than it takes to scroll, so that a slanted drag has already become one.
constexpr double kDistance = 60; // Whoever goes back to the edge has changed their mind.

bool ownsDragAt(QQuickItem *item, const QPointF &point)
{
    if (!item->isVisible() || !item->isEnabled())
        return false;
    const bool inside = item->contains(item->mapFromScene(point));
    if (item->clip() && !inside)
        return false;
    if (inside && item->property("ownsSideDrags").toBool())
        return true;
    return std::ranges::any_of(item->childItems(), [&point](QQuickItem *child) { return ownsDragAt(child, point); });
}

} // namespace

void EdgeSwipe::setWindow(QQuickWindow *window)
{
    if (window == window_)
        return;
    if (window_)
        window_->removeEventFilter(this);
    window_ = window;
    if (window_)
        window_->installEventFilter(this);
    state_ = State::Idle;
    emit windowChanged();
}

void EdgeSwipe::setEnabled(bool enabled)
{
    if (enabled == enabled_)
        return;
    enabled_ = enabled;
    // A swipe that has already begun still keeps its touches, otherwise only their end would arrive below.
    if (!enabled && state_ == State::Watching)
        state_ = State::Idle;
    emit enabledChanged();
}

bool EdgeSwipe::eventFilter(QObject *object, QEvent *event)
{
    switch (event->type()) {
    case QEvent::TouchBegin:
        begin(*static_cast<QTouchEvent *>(event));
        break;
    case QEvent::TouchUpdate:
        if (state_ == State::Watching)
            decide(*static_cast<QTouchEvent *>(event));
        if (state_ != State::Swiping)
            break;
        event->accept();
        return true;
    case QEvent::TouchEnd: {
        const State state = std::exchange(state_, State::Idle);
        if (state != State::Swiping)
            break;
        event->accept();
        const auto &points = static_cast<QTouchEvent *>(event)->points();
        if (!points.isEmpty() && points.constFirst().position().x() - start_.x() >= kDistance)
            emit swiped();
        return true;
    }
    case QEvent::TouchCancel:
        if (state_ != State::Swiping) // Otherwise it may be the one from decide().
            state_ = State::Idle;
        break;
    default:
        break;
    }
    return QObject::eventFilter(object, event);
}

void EdgeSwipe::begin(const QTouchEvent &event)
{
    state_ = State::Idle;
    if (!enabled_ || event.points().size() != 1)
        return;
    start_ = event.points().constFirst().position();
    if (start_.x() > kEdge || (!overlaid_ && ownsDragAt(window_->contentItem(), start_)))
        return;
    state_ = State::Watching;
    emit began();
}

void EdgeSwipe::decide(const QTouchEvent &event)
{
    if (event.points().size() != 1) {
        state_ = State::Idle;
        return;
    }
    const QPointF way = event.points().constFirst().position() - start_;
    if (std::hypot(way.x(), way.y()) < kDecision)
        return;
    if (way.x() < 2 * std::abs(way.y())) {
        state_ = State::Idle;
        return;
    }
    state_ = State::Swiping;
    // Whatever has begun with this finger ends without a click.
    QTouchEvent cancel(QEvent::TouchCancel, event.pointingDevice());
    QCoreApplication::sendEvent(window_, &cancel);
}
