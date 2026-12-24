// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/explanation.h"

#include <QList>
#include <QQmlEngine>

// An arrow that belongs to the text of the coach, for the board after the move.
class CoachArrow
{
    Q_GADGET
    QML_VALUE_TYPE(coachArrow)
    Q_PROPERTY(int from MEMBER from FINAL)
    Q_PROPERTY(int to MEMBER to FINAL)
    Q_PROPERTY(CoachArrow::Kind kind MEMBER kind FINAL)

public:
    enum Kind {
        Effect, // The piece attacks, pins or protects something.
        Reply, // how the opponent profits
        Better, // what would have been better, from the square where the piece stood before the move
    };
    Q_ENUM(Kind)

    int from = -1;
    int to = -1;
    Kind kind = Effect;

    bool operator==(const CoachArrow &) const = default;
};

namespace CoachArrowForeign {
Q_NAMESPACE
QML_NAMED_ELEMENT(CoachArrow)
QML_FOREIGN_NAMESPACE(CoachArrow)
} // namespace CoachArrowForeign

// Squares that the text mentions, without those of captured pieces. No square occurs twice.
QList<int> squaresFor(const core::MoveExplanation &explanation);
QList<CoachArrow> arrowsFor(const core::MoveExplanation &explanation);
