// SPDX-License-Identifier: GPL-3.0-or-later
#include "coach/summary_text.h"

#include "coach/noun_phrase.h"

#include <QCoreApplication>
#include <QStringList>

namespace {

struct Text
{
    Q_DECLARE_TR_FUNCTIONS(CoachSummary)
};

using Problem = core::GameSummary::Problem;
using KeyMoment = core::GameSummary::KeyMoment;

core::Color opponentOf(core::Color color)
{
    return color == core::Color::White ? core::Color::Black : core::Color::White;
}

// With its number, for example 9… b5
QString numberedMove(const core::Game &game, std::size_t ply, MoveNaming name)
{
    const core::Game::NodeId id = game.mainLine()[ply];
    const core::Position &before = game.node(game.node(id).parent).position;
    const bool white = before.sideToMove() == core::Color::White;
    return QString::number(before.fullmoveNumber()) + (white ? QStringLiteral(". ") : QStringLiteral("… ")) 
        + name({before, *game.node(id).move});
}

QString keyMomentText(const core::Game &game, const KeyMoment &moment, MoveNaming name)
{
    const QString move = numberedMove(game, moment.ply, name);
    const QString winner = sideName(moment.winner);
    switch (moment.kind) {
    case KeyMoment::Kind::Mistake:
        return Text::tr("Der entscheidende Moment war %1 von %2: Danach stand %3 bis zum Ende auf Gewinn.",
                        "%1: move with its number, %2: side that made it, %3: other side")
            .arg(move, sideName(opponentOf(moment.winner)), winner);
    case KeyMoment::Kind::Turn:
        return Text::tr("Ab %1 stand %2 bis zum Ende auf Gewinn.", "%1: move with its number, %2: side").arg(move, winner);
    case KeyMoment::Kind::MissedWin:
        return Text::tr("Der entscheidende Moment war %1: Davor stand %2 auf Gewinn, danach nicht mehr.",
                        "%1: move with its number, %2: side").arg(move, winner);
    }
    return {};
}

QString sideText(core::Color color, const core::GameSummary::Side &side)
{
    const QString name = sideName(color);
    if (side.moves > 0 && side.weakMoves == 0)
        return Text::tr("%1 blieb ohne Fehler.").arg(name);
    if (!side.problem)
        return {};
    const int count = side.problemCount;
    switch (*side.problem) {
    case Problem::LostMaterial:
        return Text::tr("Das häufigste Problem von %1: Mit %2 Zügen ging unnötig Material verloren.",
                        "%1: side, %2: number as a word, always at least two", count)
            .arg(name, numberWord(count));
    case Problem::MissedMaterial:
        return Text::tr("Das häufigste Problem von %1: %2 Gelegenheiten, Material zu gewinnen, blieben ungenutzt.",
                        "%1: side, %2: number as a word with a capital letter, always at least two", count)
            .arg(name, asSentence(numberWord(count)));
    case Problem::MissedMate:
        return Text::tr("Das häufigste Problem von %1: Ein erzwungenes Matt blieb %2 Mal ungenutzt.",
                        "%1: side, %2: number as a word, always at least two", count)
            .arg(name, numberWord(count));
    case Problem::KingInDanger:
        return Text::tr("Das häufigste Problem von %1: %2 Züge brachten den eigenen König in Gefahr.",
                        "%1: side, %2: number as a word with a capital letter, always at least two", count)
            .arg(name, asSentence(numberWord(count)));
    case Problem::SlowDevelopment:
        return Text::tr("Das häufigste Problem von %1: %2 Züge gingen für die Entwicklung verloren.",
                        "%1: side, %2: number as a word with a capital letter, always at least two", count)
            .arg(name, asSentence(numberWord(count)));
    }
    return {};
}

} // namespace

QString summaryText(const core::Game &game, const core::GameSummary &summary, MoveNaming name)
{
    QStringList sentences;
    if (summary.keyMoment)
        sentences << keyMomentText(game, *summary.keyMoment, name);
    sentences << sideText(core::Color::White, summary.white) << sideText(core::Color::Black, summary.black);
    sentences.removeAll(QString());
    return sentences.join(u' ');
}
