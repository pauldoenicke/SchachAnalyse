// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/move_preview.h"

#include <QCoreApplication>
#include <QInputDevice>
#include <QInputEvent>
#include <QQuickWindow>

#include <algorithm>
#include <ranges>
#include <utility>

namespace {

constexpr int kOpeningMs = 300; // Whoever only crosses the list sees nothing.
constexpr int kClosingMs = 150; // enough for the gap between two moves

MovePath pathOf(const QQuickItem *move)
{
    return move ? move->property("path").value<MovePath>() : MovePath{};
}

// The topmost move at this point of the window
QQuickItem *moveAt(QQuickItem *item, const QPointF &point)
{
    if (!item->isVisible() || !item->isEnabled())
        return nullptr;
    const bool inside = item->contains(item->mapFromScene(point));
    if (item->clip() && !inside)
        return nullptr;
    const QList<QQuickItem *> children = item->childItems();
    for (QQuickItem *child : children | std::views::reverse) {
        if (QQuickItem *found = moveAt(child, point))
            return found;
    }
    return inside && pathOf(item).node >= 0 ? item : nullptr;
}

} // namespace

MovePreview *MovePreview::create(QQmlEngine *engine, QJSEngine *)
{
    return new MovePreview(engine->singletonInstance<GameSession *>("SchachAnalyse", "GameSession"),
                           engine->singletonInstance<GameAnalysis *>("SchachAnalyse", "GameAnalysis"));
}

MovePreview::MovePreview(const GameSession *session, const GameAnalysis *analysis, QObject *parent)
    : QObject(parent), session_(session), analysis_(analysis)
{
    opening_.setSingleShot(true);
    opening_.setInterval(kOpeningMs);
    connect(&opening_, &QTimer::timeout, this, [this] { show(next_); });
    closing_.setSingleShot(true);
    closing_.setInterval(kClosingMs);
    connect(&closing_, &QTimer::timeout, this, &MovePreview::close);
    // The lines belong to the position on the board, and a new game has other ones.
    connect(session_, &GameSession::positionChanged, this, &MovePreview::close);
    connect(analysis_, &GameAnalysis::lockedChanged, this, &MovePreview::close);
    QCoreApplication::instance()->installEventFilter(this);
}

bool MovePreview::eventFilter(QObject *object, QEvent *event)
{
    switch (event->type()) {
    case QEvent::MouseMove:
        // Where a finger touches the window, Qt Quick reports a hovering mouse as well, even after the finger is gone.
        if (static_cast<QInputEvent *>(event)->device()->type() == QInputDevice::DeviceType::Mouse)
            setTouched(false);
        break;
    case QEvent::TouchBegin:
        setTouched(true);
        [[fallthrough]];
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd:
        // The window passes them on to its items as events of the same type.
        if (object->isWindowType() && withholds(object, *static_cast<QTouchEvent *>(event))) {
            event->accept();
            return true;
        }
        break;
    default:
        break;
    }
    return QObject::eventFilter(object, event);
}

bool MovePreview::withholds(QObject *window, const QTouchEvent &event)
{
    if (event.type() == QEvent::TouchBegin)
        holding_ = cancelled_ = false;
    touchScreen_ = event.pointingDevice();
    fingers_ = static_cast<int>(std::ranges::count_if(event.points(), [](const QEventPoint &point) {
        return point.state() != QEventPoint::Released;
    }));
    if (holding_ && fingers_ > 1)
        cancelTouch(window);
    if (event.type() != QEvent::TouchEnd)
        return cancelled_;
    holding_ = false;
    return std::exchange(cancelled_, false);
}

void MovePreview::cancelTouch(QObject *window)
{
    holding_ = false;
    cancelled_ = true;
    QTouchEvent cancel(QEvent::TouchCancel, touchScreen_);
    QCoreApplication::sendEvent(window, &cancel);
}

void MovePreview::point(QQuickItem *move)
{
    if (touched_)
        return;
    if (source_) {
        show(move);
        return;
    }
    next_ = move;
    opening_.start();
}

void MovePreview::show(QQuickItem *move)
{
    opening_.stop();
    const core::Game &game = session_->game();
    const MovePath path = pathOf(move);
    // While the analysis is locked, not even lines that were added to the game before.
    if (analysis_->isLocked() || !path.leadsThrough(game)) {
        close();
        return;
    }
    closing_.stop();
    const core::Game::Node &start = game.node(static_cast<core::Game::NodeId>(path.node));
    core::Position position = start.position;
    std::optional<core::Move> last = start.move;
    for (const core::Move &step : path.movesIn(game) | std::views::take(path.count)) {
        position = *position.after(step);
        last = step;
    }
    board_.show(position, last);
    setSource(move);
}

void MovePreview::leave(QQuickItem *move)
{
    if (move == next_)
        opening_.stop();
    if (source_ && move == source_)
        closing_.start();
}

void MovePreview::refresh(QQuickItem *move)
{
    if (source_ && move == source_)
        show(move);
}

void MovePreview::hold(QQuickItem *move)
{
    if (fingers_ > 1) {
        cancelTouch(move->window());
        return;
    }
    holding_ = true;
    move->setKeepMouseGrab(true);
    move->setKeepTouchGrab(true);
    show(move);
}

void MovePreview::drag(QQuickItem *held, double x, double y)
{
    // The list may have removed it meanwhile.
    if (!held->window())
        return;
    QQuickItem *move = moveAt(held->window()->contentItem(), held->mapToScene({x, y}));
    if (move && move != source_)
        show(move);
}

void MovePreview::close()
{
    opening_.stop();
    closing_.stop();
    setSource(nullptr);
}

void MovePreview::setTouched(bool touched)
{
    if (touched == touched_)
        return;
    touched_ = touched;
    emit touchedChanged();
}

void MovePreview::setSource(QQuickItem *move)
{
    if (move == source_)
        return;
    if (source_)
        source_->disconnect(this);
    source_ = move;
    if (move) {
        connect(move, &QObject::destroyed, this, &MovePreview::close);
        connect(move, &QQuickItem::visibleChanged, this, &MovePreview::close);
        connect(move, &QQuickItem::enabledChanged, this, &MovePreview::close);
    }
    emit sourceChanged();
}
