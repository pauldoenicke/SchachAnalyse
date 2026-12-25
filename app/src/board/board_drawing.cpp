// SPDX-License-Identifier: GPL-3.0-or-later
#include "board/board_drawing.h"

#include <QLineF>

#include <algorithm>
#include <cmath>

namespace {

// In units of one square
constexpr double kStartGap = 0.3; // keeps the piece at the start visible
constexpr double kHalfShaft = 0.1;
constexpr double kHalfHead = 0.26;
constexpr double kHeadLength = 0.38;

QPointF center(int square)
{
    return {square % 8 + 0.5, 7 - square / 8 + 0.5};
}

QPointF direction(QPointF from, QPointF to)
{
    return (to - from) / QLineF(from, to).length();
}

QPointF left(QPointF direction)
{
    return {direction.y(), -direction.x()};
}

} // namespace

QList<QPointF> DrawnShape::outlineOf(double thickness) const
{
    if (from == to)
        return {};
    const double halfShaft = kHalfShaft * thickness;
    const double halfHead = kHalfHead * thickness;
    const QPointF start = center(from);
    const QPointF tip = center(to);
    const QPointF distance = tip - start;
    const bool knight = std::abs(distance.x() * distance.y()) == 2;
    // The long leg comes first, as people describe the move.
    const QPointF corner = std::abs(distance.x()) > std::abs(distance.y()) ? QPointF(tip.x(), start.y())
                                                                           : QPointF(start.x(), tip.y());
    const QPointF first = direction(start, knight ? corner : tip);
    const QPointF last = direction(knight ? corner : start, tip);
    const QPointF begin = start + first * kStartGap;
    const QPointF neck = tip - last * kHeadLength * thickness;

    QList<QPointF> outline{begin + left(first) * halfShaft};
    if (knight)
        outline << corner + (left(first) + left(last)) * halfShaft;
    outline << neck + left(last) * halfShaft << neck + left(last) * halfHead << tip
            << neck - left(last) * halfHead << neck - left(last) * halfShaft;
    if (knight)
        outline << corner - (left(first) + left(last)) * halfShaft;
    outline << begin - left(first) * halfShaft << outline.constFirst();
    return outline;
}

void BoardDrawing::toggle(int from, int to, int color)
{
    if (frozen_)
        return;
    QList<DrawnShape> &shapes = from == to ? squares_ : arrows_;
    const auto same = std::ranges::find_if(shapes, [=](const DrawnShape &shape) {
        return shape.from == from && shape.to == to;
    });
    if (same == shapes.end())
        shapes.append({from, to, color});
    else if (same->color == color)
        shapes.erase(same);
    else
        same->color = color;
    emit changed();
}

void BoardDrawing::clear()
{
    if (!frozen_)
        replace({}, {});
}

void BoardDrawing::setFrozen(bool frozen)
{
    if (frozen == frozen_)
        return;
    frozen_ = frozen;
    emit frozenChanged();
}

void BoardDrawing::replace(const QList<DrawnShape> &squares, const QList<DrawnShape> &arrows)
{
    const auto same = [](const QList<DrawnShape> &a, const QList<DrawnShape> &b) {
        return std::ranges::equal(a, b, [](const DrawnShape &x, const DrawnShape &y) {
            return x.from == y.from && x.to == y.to && x.color == y.color;
        });
    };
    if (same(squares, squares_) && same(arrows, arrows_))
        return;
    squares_ = squares;
    arrows_ = arrows;
    emit changed();
}
