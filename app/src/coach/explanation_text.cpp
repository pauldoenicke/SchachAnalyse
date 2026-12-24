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

QString punishmentText(const core::Alternative &punishment, MoveNaming name)
{
    const core::Reason &reason = punishment.reason;
    const QString move = name(punishment.first);
    const QString side = sideName(reason.player);
    switch (reason.motif) {
    case Motif::Checkmate:
    case Motif::BackRankMate: return Text::tr("Das erlaubt %1 das sofortige Matt mit %2.", "%1: side, %2: move").arg(side, move);
    case Motif::ForcedMate:
        return Text::tr("Danach erzwingt %1 mit %2 das Matt in spätestens %3 Zügen.",
                        "%1: side, %2: move, %3: number as a word, always at least two", reason.number + 1)
            .arg(side, move, numberWord(reason.number + 1));
    case Motif::CapturedLoosePiece:
        return asSentence(Text::tr("%1 ist nicht gedeckt, %2 gewinnt mit %3 %4.",
                                   "%1: piece on a square as subject, %2: side, %3: move, %4: won pieces as object")
                              .arg(pieceOnSquare(reason.pieces[1], Role::Subject), side, move, materialText(reason.material)));
    case Motif::MaterialGain:
        return Text::tr("Nach %1 gewinnt %2 %3.", "%1: move, %2: side, %3: won pieces as object").arg(move, side, materialText(reason.material));
    case Motif::LaterGain:
        if (reason.move->move == punishment.first.move) {
            return (isCapturedPiece(reason.material, *reason.move)
                        ? Text::tr("Nach %1 gewinnt %2 %3.", "%1: move, %2: side, %3: won pieces as object")
                        : Text::tr("Nach %1 gewinnt %2 unterm Strich %3.", "%1: move, %2: side, %3: won pieces as object"))
                .arg(move, side, materialText(reason.material));
        }
        if (reason.move->move.promotion) {
            return Text::tr("Nach %1 verwandelt %2 kurz darauf mit %3 einen Bauern.",
                            "%1: move, %2: side that made it, %3: a later move of the same side")
                .arg(move, side, name(*reason.move));
        }
        if (!isCapturedPiece(reason.material, *reason.move)) {
            return Text::tr("Nach %1 folgt kurz darauf %2, und unterm Strich gewinnt %3 %4.",
                            "%1: move, %2: a later move of the same side, %3: side that made both, %4: won pieces as object")
                .arg(move, name(*reason.move), side, materialText(reason.material));
        }
        return Text::tr("Nach %1 gewinnt %2 kurz darauf mit %3 %4.",
                        "%1: move, %2: side that made it, %3: a later move of the same side, %4: won pieces as object")
            .arg(move, side, name(*reason.move), materialText(reason.material));
    default: break;
    }
    const QString answer = reasonText(reason, variantOf(punishment.first), nullptr, name);
    if (reason.motif > Motif::LaterGain && reason.motif < Motif::OfferedPawn)
        return answer;
    return core::isDecisive(reason.motif)
        ? Text::tr("Das erlaubt %1: %2", "%1: move, %2: complete sentence about it").arg(move, answer)
        : Text::tr("Die beste Antwort ist %1: %2", "%1: move, %2: complete sentence about it").arg(move, answer);
}

QString nextText(const core::NextStep &next, MoveNaming name)
{
    const QString move = name(next.move.first);
    const QString answer = reasonText(next.move.reason, variantOf(next.move.first), nullptr, name);
    if (!next.reply)
        return Text::tr("Am stärksten ist jetzt %1: %2", "%1: reply of the opponent, %2: complete sentence about it").arg(move, answer);
    return Text::tr("Auf %1 folgt am besten %2: %3", "%1: reply of the opponent, %2: next move, %3: complete sentence about it")
        .arg(name(*next.reply), move, answer);
}

// Is the move that the reason names the better one itself? Then the sentence must not name it twice.
bool startsWith(const core::Reason &reason, const core::Alternative &better)
{
    return reason.move->move == better.first.move && reason.move->position.repeats(better.first.position);
}

// For a move of a good class that overlooked a mate, although that hardly matters any more
QString mateText(const core::Alternative &better, MoveNaming name)
{
    const QString move = name(better.first);
    switch (better.reason.motif) {
    case Motif::Checkmate:
    case Motif::BackRankMate: return Text::tr("Mit %1 war sofort Matt möglich.").arg(move);
    case Motif::ForcedMate:
        return Text::tr("Mit %1 ließ sich das Matt in spätestens %2 Zügen erzwingen.",
                        "%1: move, %2: number as a word, always at least two", better.reason.number + 1)
            .arg(move, numberWord(better.reason.number + 1));
    default: return Text::tr("Mit %1 ließ sich das schnelle Matt verhindern.").arg(move);
    }
}

// Always begins with the better move.
QString betterText(const core::MoveExplanation &explanation, MoveNaming name)
{
    const core::Alternative &better = *explanation.better;
    const core::Reason &reason = better.reason;
    const QString move = name(better.first);
    const QString side = sideName(reason.player);
    const bool allowsMate = explanation.punishment && core::isMate(explanation.punishment->reason.motif);
    if (allowsMate && !core::isDecisive(reason.motif))
        return Text::tr("Besser war %1, das hätte das schnelle Matt verhindert.").arg(move);
    switch (reason.motif) {
    case Motif::Checkmate:
    case Motif::BackRankMate: return Text::tr("Besser war %1 mit sofortigem Matt.").arg(move);
    case Motif::ForcedMate:
        return Text::tr("Besser war %1, das erzwingt Matt in spätestens %2 Zügen.",
                        "%1: move, %2: number as a word, always at least two", reason.number + 1)
            .arg(move, numberWord(reason.number + 1));
    case Motif::CapturedLoosePiece:
    case Motif::MaterialGain:
        return Text::tr("Besser war %1, damit hätte %2 %3 gewonnen.", "%1: move, %2: side, %3: won pieces as object")
            .arg(move, side, materialText(reason.material));
    case Motif::PreventsCapture:
        return Text::tr("Besser war %1, denn danach lohnt sich %2 nicht mehr.", "%1: move, %2: capture by the opponent")
            .arg(move, name(*reason.move));
    case Motif::PlainMove: return Text::tr("Besser war %1.").arg(move);
    case Motif::Plan:
        if (moveName(*reason.move) == moveName(*reason.followUp))
            return Text::tr("Besser war %1.").arg(move);
        return Text::tr("Besser war %1, auf %2 folgt dann %3.", "%1: move, %2: reply of the opponent, %3: next move of the same side")
            .arg(move, name(*reason.move), name(*reason.followUp));
    case Motif::LaterGain:
        if (startsWith(reason, better)) {
            return Text::tr("Besser war %1, damit hätte %2 %3 gewonnen.", "%1: move, %2: side, %3: won pieces as object")
                .arg(move, side, materialText(reason.material));
        }
        break;
    case Motif::KingHunt:
        if (startsWith(reason, better)) {
            return Text::tr("Besser war %1, danach kommt der König von %2 nicht mehr zur Ruhe und muss mehrere Schachs aushalten.",
                            "%1: move with check, %2: other side")
                .arg(move, sideName(better.first.position.after(better.first.move)->sideToMove()));
        }
        break;
    case Motif::LaterCastlingLoss:
        if (startsWith(reason, better)) {
            return Text::tr("Besser war %1, denn danach muss der König ziehen und %2 darf nicht mehr rochieren.",
                            "%1: move with check, %2: other side")
                .arg(move, sideName(better.first.position.after(better.first.move)->sideToMove()));
        }
        break;
    case Motif::LaterPassedPawn:
        if (startsWith(reason, better)) {
            return Text::tr("Besser war %1 mit einem Freibauern auf %2, den kein gegnerischer Bauer mehr aufhalten kann.",
                            "%1: move, %2: square")
                .arg(move, squareName(reason.pieces[0].square));
        }
        break;
    case Motif::LaterPawnEndgame:
        if (startsWith(reason, better))
            return Text::tr("Besser war %1 mit einem guten Endspiel, in dem nur Könige und Bauern übrig sind.").arg(move);
        break;
    default: break;
    }
    return Text::tr("Besser war %1: %2", "%1: move, %2: complete sentence about it")
        .arg(move, reasonText(reason, variantOf(better.first), nullptr, name));
}

} // namespace

QString explanationText(const core::MoveExplanation &explanation, MoveNaming name)
{
    QStringList sentences;
    // For a mistake, the opening does not matter.
    if (explanation.moveClass == core::MoveClass::Theory && !explanation.better) {
        sentences << (explanation.opening ? openingText(*explanation.opening)
                                          : Text::tr("Der Zug folgt weiter der Eröffnungstheorie."));
    }
    const core::Reason *previous = nullptr;
    for (const core::Reason &reason : explanation.reasons) {
        // With a next step, the standing alone is enough.
        const bool isShort = reason.motif == Motif::PlainMove && explanation.next;
        sentences << (isShort ? standingText(reason, variantOf(explanation.played), name)
                              : reasonText(reason, variantOf(explanation.played), previous, name));
        previous = &reason;
    }
    if (explanation.next)
        sentences << nextText(*explanation.next, name);
    if (explanation.punishment)
        sentences << punishmentText(*explanation.punishment, name);
    if (explanation.better)
        sentences << (core::hadBetterMove(explanation.moveClass) ? betterText(explanation, name) : mateText(*explanation.better, name));
    return sentences.join(u' ');
}
