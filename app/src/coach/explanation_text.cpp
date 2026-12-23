// SPDX-License-Identifier: GPL-3.0-or-later
#include "coach/explanation_text.h"

#include "coach/move_name.h"
#include "coach/noun_phrase.h"
#include "coach/reason_text.h"
#include "core/coach/effects.h"

#include <QCoreApplication>
#include <QStringList>

namespace {

using core::Motif;
using core::Standing;

constexpr std::size_t kShownPlies = 2;

struct Text
{
    Q_DECLARE_TR_FUNCTIONS(CoachExplanation)
};

// Consecutive moves of one side differ, but going back to a move shows the same text again.
int variantOf(const core::MoveInPosition &move)
{
    return move.position.fullmoveNumber() + (move.position.sideToMove() == core::Color::Black ? 1 : 0);
}

QString openingText(const core::Opening &opening)
{
    return Text::tr("Das ist Eröffnungstheorie: %1.", "name of the opening").arg(QString::fromUtf8(opening.name.data(), opening.name.size()));
}

QString continuationText(const core::Alternative &alternative)
{
    const core::Position after = *alternative.first.position.after(alternative.first.move);
    const std::vector<core::Move> &moves = alternative.continuation;
    return movesText({after, moves.front()}, {moves.begin() + 1, moves.end()}, kShownPlies);
}

QString punishmentText(const core::Alternative &punishment)
{
    const core::Reason &reason = punishment.reason;
    const QString move = moveName(punishment.first);
    const QString side = sideName(reason.player);
    switch (reason.motif) {
    case Motif::Checkmate:
    case Motif::BackRankMate: return Text::tr("Das erlaubt %1 das sofortige Matt mit %2.").arg(side, move);
    case Motif::ForcedMate:
        return Text::tr("Danach erzwingt %1 mit %2 das Matt in spätestens %n Zügen.", "always at least two", reason.number + 1)
            .arg(side, move);
    case Motif::CapturedLoosePiece:
        return asSentence(Text::tr("%1 ist nicht gedeckt, %2 gewinnt mit %3 %4.")
                              .arg(pieceOnSquare(reason.pieces[1], Role::Subject), side, move, materialText(reason.material)));
    case Motif::MaterialGain: return Text::tr("Nach %1 gewinnt %2 %3.").arg(move, side, materialText(reason.material));
    default: break;
    }
    const QString answer = reasonText(reason, variantOf(punishment.first));
    return core::isDecisive(reason.motif)
        ? Text::tr("Das erlaubt %1: %2", "%2 is a complete sentence").arg(move, answer)
        : Text::tr("Die beste Antwort ist %1: %2", "%2 is a complete sentence").arg(move, answer);
}

QString betterText(const core::MoveExplanation &explanation)
{
    const core::Alternative &better = *explanation.better;
    const bool allowsMate = explanation.punishment && explanation.punishment->reason.motif <= Motif::ForcedMate;
    // Then the sentence before already says how the standing changed.
    const bool standingKnown = !explanation.reasons.empty() && explanation.reasons.back().motif == Motif::WorseStanding;
    const core::Reason &reason = better.reason;
    const QString move = moveName(better.first);
    const QString side = sideName(reason.player);
    switch (reason.motif) {
    case Motif::Checkmate:
    case Motif::BackRankMate: return Text::tr("Mit %1 hätte %2 sofort mattgesetzt.").arg(move, side);
    case Motif::ForcedMate:
        return Text::tr("Mit %1 hätte %2 das Matt in spätestens %n Zügen erzwungen.", "always at least two", reason.number + 1)
            .arg(move, side);
    case Motif::CapturedLoosePiece:
    case Motif::MaterialGain:
        return Text::tr("Mit %1 hätte %2 %3 gewonnen.").arg(move, side, materialText(reason.material));
    case Motif::PlainMove:
        if (allowsMate)
            return Text::tr("%1 hätte das erzwungene Matt vermieden.").arg(move);
        if (reason.after > reason.before && !standingKnown) {
            switch (reason.after) {
            case Standing::Won: return Text::tr("Mit %1 stünde %2 auf Gewinn.").arg(move, side);
            case Standing::Better: return Text::tr("Mit %1 stünde %2 besser.").arg(move, side);
            case Standing::Equal: return Text::tr("Mit %1 wäre die Stellung ausgeglichen geblieben.").arg(move);
            default: return Text::tr("%1 hätte mehr Widerstand geleistet.").arg(move);
            }
        }
        if (better.continuation.empty())
            return Text::tr("Genauer war %1.").arg(move);
        return Text::tr("Genauer war %1, zum Beispiel mit der Folge %2.", "%2: a few moves")
            .arg(move, continuationText(better));
    default:
        return Text::tr("Besser war %1: %2", "%2 is a complete sentence")
            .arg(move, reasonText(reason, variantOf(better.first)));
    }
}

} // namespace

QString explanationText(const core::MoveExplanation &explanation)
{
    QStringList sentences;
    if (explanation.opening)
        sentences << openingText(*explanation.opening);
    else if (explanation.moveClass == core::MoveClass::Theory)
        sentences << Text::tr("Der Zug folgt weiter der Eröffnungstheorie.");
    const core::Reason *previous = nullptr;
    for (const core::Reason &reason : explanation.reasons) {
        sentences << reasonText(reason, variantOf(explanation.played), previous);
        previous = &reason;
    }
    if (explanation.punishment)
        sentences << punishmentText(*explanation.punishment);
    if (explanation.better)
        sentences << betterText(explanation);
    return sentences.join(u' ');
}
