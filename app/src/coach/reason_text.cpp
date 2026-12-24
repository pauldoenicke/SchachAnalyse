// SPDX-License-Identifier: GPL-3.0-or-later
#include "coach/reason_text.h"

#include "coach/move_name.h"
#include "coach/noun_phrase.h"

#include <QCoreApplication>
#include <QStringList>

namespace {

using core::Motif;
using core::Standing;

core::Color opponentOf(const core::Reason &reason)
{
    return reason.player == core::Color::White ? core::Color::Black : core::Color::White;
}

// Every text is a whole sentence with placeholders. Nothing is put together from parts of sentences, because
// their order differs between languages.
class Sentence
{
    Q_DECLARE_TR_FUNCTIONS(CoachReason)

public:
    Sentence(const core::Reason &reason, int variant, MoveNaming name) : reason_(reason), variant_(variant), name_(name) { }

    QString text() const;
    // Empty if there is no special sentence with a pronoun.
    QString continued() const;
    QString standing() const;

private:
    QString piece(int index, Role role) const { return pieceOnSquare(reason_.pieces[index], role); }
    QString alone(int index, Role role) const { return pieceAlone(reason_.pieces[index].piece.type, role); }
    QString square(int index) const { return squareName(reason_.pieces[index].square); }
    QString number() const { return numberWord(reason_.number); }
    QString file(int index) const { return square(index).first(1); }
    QString player() const { return sideName(reason_.player); }
    QString opponent() const { return sideName(opponentOf(reason_)); }
    QString material() const { return materialText(reason_.material); }
    QString move() const { return name_(*reason_.move); }
    bool evensMaterial() const { return reason_.number == 0 && reason_.previousNumber < 0; }
    QString choose(const QStringList &sentences) const { return sentences[variant_ % sentences.size()]; }

    QString fork() const;
    QString sacrifice() const;
    QString onlyGoodMove() const;
    QString recapture() const;
    QString trade() const;
    QString plainMove() const;
    QString worseStanding() const;

    const core::Reason &reason_;
    int variant_;
    MoveNaming name_;
};

QString Sentence::text() const
{
    switch (reason_.motif) {
    case Motif::Checkmate:
        return choose({tr("%1 setzt %2 matt.", "%1: piece as subject, %2: king as object"),
                       tr("Das ist matt, denn %1 greift %2 an und es gibt keinen Ausweg mehr.", "%1: piece as subject, %2: king as object")})
            .arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::BackRankMate:
        return tr("%1 setzt auf der Grundreihe matt, weil die eigenen Figuren %2 den Fluchtweg versperren.",
                  "%1: piece as subject, %2: king as indirect object")
            .arg(piece(0, Role::Subject), piece(1, Role::Recipient));
    case Motif::Stalemate:
        return tr("Patt: %1 hat keinen legalen Zug mehr, die Partie endet remis.").arg(opponent());
    case Motif::InsufficientMaterial:
        return tr("Remis: Mit dem verbliebenen Material kann keine Seite mehr mattsetzen.");
    case Motif::RepeatedPosition:
        return tr("Remis durch Stellungswiederholung: Diese Stellung stand schon mindestens zweimal auf dem Brett.");
    case Motif::MovesWithoutProgress:
        return tr("Remis: Seit 75 Zügen wurde weder geschlagen noch ein Bauer gezogen.");
    case Motif::ForcedMate:
        if (reason_.number == 1)
            return tr("Das Matt im nächsten Zug ist nicht mehr zu verhindern.");
        return variant_ % 2 == 0
            ? tr("%1 setzt jetzt in spätestens %2 Zügen matt.", "%1: side, %2: number as a word, always at least two", reason_.number)
                  .arg(player(), number())
            : tr("Das Matt ist nicht mehr abzuwenden, es dauert höchstens noch %1 Züge.",
                 "%1: number as a word, always at least two", reason_.number)
                  .arg(number());
    case Motif::Sacrifice: return sacrifice();
    case Motif::OnlyLegalMove:
        return variant_ % 2 == 0 ? tr("%1 hat keinen anderen legalen Zug.").arg(player())
                                 : tr("Der Zug ist erzwungen, einen anderen legalen gibt es nicht.");
    case Motif::OnlyGoodMove: return onlyGoodMove();
    case Motif::Promotion:
        return tr("Der Bauer erreicht %1 und verwandelt sich in %2.", "%1: square, %2: new piece as object")
            .arg(square(0), newPiece(reason_.pieces[0].piece.type));
    case Motif::Fork: return fork();
    case Motif::DiscoveredAttack:
        return tr("Der Zug macht den Weg frei, denn %1 greift jetzt %2 an und gewinnt %3.",
                  "%1: piece behind the moved one as subject, %2: target as object, %3: won pieces as object")
            .arg(piece(1, Role::Subject), piece(2, Role::Object), material());
    case Motif::Skewer:
        return tr("%1 greift %2 an, und wenn die Figur weicht, fällt dahinter %3.",
                  "%1: piece as subject, %2: attacked piece as object, %3: piece behind it as subject")
            .arg(piece(0, Role::Subject), piece(1, Role::Object), piece(2, Role::Subject));
    case Motif::RemovedDefender:
        return tr("Damit fällt die Figur, die %1 gedeckt hat, und %2 gewinnt %3.",
                  "%1: piece as object, %2: side, %3: won pieces as object")
            .arg(piece(1, Role::Object), player(), material());
    case Motif::OverloadedDefender:
        return tr("%1 ist überlastet und kann %2 und %3 nicht zugleich decken, deshalb gewinnt %4 %5.",
                  "%1: piece as subject, %2 and %3: pieces as object, %4: side, %5: won pieces as object")
            .arg(piece(0, Role::Subject), piece(1, Role::Object), piece(2, Role::Object), player(), material());
    case Motif::CapturedLoosePiece:
        return tr("%1 war nicht gedeckt, %2 gewinnt %3.", "%1: piece as subject, %2: side, %3: won pieces as object")
            .arg(piece(1, Role::Subject), player(), material());
    case Motif::MaterialGain:
        return choose({tr("%1 gewinnt dadurch %2.", "%1: side, %2: won pieces as object"),
                       tr("Das bringt %1 %2 ein.", "%1: side, %2: won pieces as object")})
            .arg(player(), material());
    case Motif::DoubleCheck:
        return tr("Mit einem Doppelschach greifen %1 und %2 den König zugleich an, er muss ziehen.", "%1 and %2: pieces as subject")
            .arg(piece(0, Role::Subject), piece(1, Role::Subject));
    case Motif::DiscoveredCheck:
        return tr("%1 macht den Weg frei, dahinter gibt %2 Schach.", "%1: moved piece as subject, %2: piece behind it as subject")
            .arg(piece(0, Role::Subject), piece(1, Role::Subject));
    case Motif::AvertedMate:
        return choose({tr("Der Zug wehrt das drohende Matt durch %1 ab.", "%1: move"),
                       tr("Es drohte Matt durch %1, das ist jetzt verhindert.", "%1: move")})
            .arg(move());
    case Motif::MateThreat:
        return variant_ % 2 == 0 ? tr("Es droht Matt durch %1.", "%1: move").arg(move())
                                 : tr("%1 droht, mit %2 mattzusetzen.", "%1: side, %2: move").arg(player(), move());
    case Motif::KingLosesCastling:
        return tr("%1 muss mit dem König ziehen und darf danach nicht mehr rochieren.").arg(opponent());
    case Motif::KingsideCastling:
        return choose({tr("Mit der kurzen Rochade bringt %1 den König aus der Mitte und den Turm ins Spiel."),
                       tr("%1 rochiert kurz, damit verlässt der König die Mitte und der Turm kommt ins Spiel.")})
            .arg(player());
    case Motif::QueensideCastling:
        return choose({tr("Mit der langen Rochade bringt %1 den König aus der Mitte und den Turm ins Spiel."),
                       tr("%1 rochiert lang, damit verlässt der König die Mitte und der Turm kommt ins Spiel.")})
            .arg(player());
    case Motif::CheckCapturesAttacker:
        return tr("%1 schlägt %2 und beendet damit das Schach.", "%1: piece without its square as subject, %2: captured piece as object")
            .arg(alone(0, Role::Subject), piece(1, Role::Object));
    case Motif::CheckBlocked:
        return tr("%1 stellt sich dazwischen und schirmt den König gegen %2 ab.", "%1: piece as subject, %2: piece as object")
            .arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::CheckEvaded: return tr("Der König weicht dem Schach aus und geht nach %1.").arg(square(0));
    case Motif::SimplifyingTrade: return tr("%1 hat mehr Material und vereinfacht die Stellung durch Abtausch.").arg(player());
    case Motif::Trade: return trade();
    case Motif::Recapture: return recapture();
    case Motif::Capture:
        if (evensMaterial()) {
            return tr("%1 schlägt %2, das Material ist wieder ausgeglichen.",
                      "%1: piece without its square as subject, %2: captured piece as object")
                .arg(alone(0, Role::Subject), piece(1, Role::Object));
        }
        return tr("%1 schlägt %2.", "%1: piece without its square as subject, %2: captured piece as object")
            .arg(alone(0, Role::Subject), piece(1, Role::Object));
    case Motif::Check: return tr("%1 gibt Schach.").arg(piece(0, Role::Subject));
    case Motif::EscapedAttack:
        return tr("%1 weicht nach %2 aus.", "%1: attacked piece as subject, %2: square")
            .arg(attackedPiece(reason_.pieces[0].piece.type), square(0));
    case Motif::Pin:
        return tr("%1 fesselt %2, denn dahinter steht %3.",
                  "%1: piece as subject, %2: pinned piece as object, %3: piece behind it as subject")
            .arg(piece(0, Role::Subject), piece(1, Role::Object), piece(2, Role::Subject));
    case Motif::AttacksPinnedPiece:
        return tr("%1 greift %2 an, eine gefesselte Figur.", "%1: piece as subject, %2: piece as object")
            .arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::Interference:
        return tr("%1 unterbricht die Deckung, %2 schützt %3 nicht mehr.", "%1 and %2: pieces as subject, %3: piece as object")
            .arg(piece(0, Role::Subject), piece(1, Role::Subject), piece(2, Role::Object));
    case Motif::DoubleThreat:
        return tr("%1 greift %2 und %3 an.", "%1: piece as subject, %2 and %3: pieces as object")
            .arg(piece(0, Role::Subject), piece(1, Role::Object), piece(2, Role::Object));
    case Motif::SeveralThreats:
        return tr("%1 bedroht jetzt %2 und %3 zugleich.", "%1: side, %2 and %3: pieces as object")
            .arg(player(), piece(0, Role::Object), piece(1, Role::Object));
    case Motif::Threat:
        return choose({tr("%1 greift %2 an.", "%1: piece as subject, %2: piece as object"),
                       tr("%1 nimmt %2 ins Visier.", "%1: piece as subject, %2: piece as object")})
            .arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::CaptureThreat:
        return tr("%1 droht jetzt, mit %2 %3 zu gewinnen.", "%1: side, %2: move, %3: piece as object")
            .arg(player(), move(), piece(0, Role::Object));
    case Motif::Protection:
        return tr("%1 deckt %2 gegen den Angriff.", "%1: piece as subject, %2: piece as object")
            .arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::BlockedAttack:
        return tr("%1 stellt sich schützend zwischen %2 und %3.", "%1: piece as subject, %2: attacker as object, %3: own piece as object")
            .arg(piece(0, Role::Subject), piece(1, Role::Object), piece(2, Role::Object));
    case Motif::ReleasedPin: return tr("Damit ist %1 nicht mehr gefesselt.").arg(piece(0, Role::Subject));
    case Motif::TradeOffer:
        return tr("%1 bietet %2 an.", "%1: side, %2: trade of the queens, the rooks and so on, as object")
            .arg(player(), tradeOf(reason_.pieces[0].piece.type));
    case Motif::LaterGain:
        if (reason_.move->move.promotion)
            return tr("%1 verwandelt kurz darauf mit %2 einen Bauern.", "%1: side, %2: move").arg(player(), move());
        if (!isCapturedPiece(reason_.material, *reason_.move)) {
            return tr("Kurz darauf folgt %1, und unterm Strich gewinnt %2 %3.", "%1: move, %2: side, %3: won pieces as object")
                .arg(move(), player(), material());
        }
        return tr("%1 gewinnt kurz darauf mit %2 %3.", "%1: side, %2: move, %3: won pieces as object").arg(player(), move(), material());
    case Motif::LaterMateThreat:
        return tr("Bald folgt %1 und droht Matt mit %2.", "%1: move, %2: the mating move").arg(move(), name_(*reason_.followUp));
    case Motif::LaterThreat:
        return tr("Bald folgt %1 mit Angriff auf %2.", "%1: move, %2: piece as object").arg(move(), piece(1, Role::Object));
    case Motif::KingHunt:
        return tr("Danach gerät der König von %1 unter Beschuss: %2 gibt mehrmals Schach, zuerst mit %3.",
                  "%1 and %2: sides, %3: move")
            .arg(opponent(), player(), move());
    case Motif::LaterCastlingLoss:
        return tr("Nach %1 muss der König ziehen, und %2 darf nicht mehr rochieren.", "%1: move, %2: side").arg(move(), opponent());
    case Motif::LaterPassedPawn:
        return tr("Nach %1 hat %2 einen Freibauern auf %3, den kein gegnerischer Bauer mehr aufhalten kann.",
                  "%1: move, %2: side, %3: square")
            .arg(move(), player(), square(0));
    case Motif::LaterPawnEndgame:
        return tr("Nach %1 sind nur noch Könige und Bauern übrig, und dieses Endspiel ist gut für %2.", "%1: move, %2: side")
            .arg(move(), player());
    case Motif::KingInvades:
        return tr("Danach dringt der König von %1 bis %2 vor, im Endspiel ist er eine starke Figur.", "%1: side, %2: square")
            .arg(player(), square(0));
    case Motif::MoreDevelopment:
        return tr("%1 hat danach mehr Figuren im Spiel, bei %2 stehen noch %3 Leichtfiguren (Springer und Läufer) auf ihren "
                  "Ausgangsfeldern.",
                  "%1 and %2: sides, %3: number as a word, always at least two", reason_.number)
            .arg(player(), opponent(), number());
    case Motif::GainedTime:
        return tr("%1 gewinnt danach Zeit: %2 muss %3 Mal eine angegriffene Figur retten, zuerst nach %4.",
                  "%1 and %2: sides, %3: number as a word, always at least two, %4: move", reason_.number)
            .arg(player(), opponent(), number(), move());
    case Motif::OfferedPawn: return tr("%1 bietet %2 als Opfer an.", "%1: side, %2: pawn as object").arg(player(), piece(0, Role::Object));
    case Motif::NewPassedPawn:
        return tr("%1 ist jetzt ein Freibauer, den kein gegnerischer Bauer mehr aufhalten kann.").arg(piece(0, Role::Subject));
    case Motif::AdvancedPassedPawn:
        return reason_.number == 1
            ? tr("Der Freibauer auf %1 steht direkt vor der Umwandlung.").arg(square(0))
            : tr("Der Freibauer auf %1 braucht nur noch %2 Züge bis zur Umwandlung.",
                 "%1: square, %2: number as a word, always at least two", reason_.number)
                  .arg(square(0), number());
    case Motif::KingSupportsPawn: return tr("Der König unterstützt jetzt den Freibauern auf %1.").arg(square(1));
    case Motif::StopsPassedPawn:
        return tr("%1 stellt sich dem Freibauern auf %2 in den Weg.", "%1: piece as subject, %2: square").arg(piece(0, Role::Subject), square(1));
    case Motif::KingHeadsForPawn: return tr("Der König macht sich auf den Weg zum Bauern auf %1.").arg(square(1));
    case Motif::Opposition:
        return tr("Die Könige stehen sich direkt gegenüber und %1 muss ausweichen, das nennt man Opposition.").arg(opponent());
    case Motif::ActiveKing: return tr("Im Endspiel ist der König eine starke Figur, hier rückt er näher ans Zentrum.");
    case Motif::PreparesCastling: return tr("Damit kann %1 als Nächstes rochieren.").arg(player());
    case Motif::Development:
        return variant_ % 2 == 0 ? tr("%1 entwickelt %2 nach %3.", "%1: side, %2: piece without its square as object, %3: square")
                                       .arg(player(), alone(0, Role::Object), square(0))
                                 : tr("%1 kommt auf %2 ins Spiel.", "%1: piece without its square as subject, %2: square")
                                       .arg(alone(0, Role::Subject), square(0));
    case Motif::CenterPawn:
        return choose({tr("%1 besetzt das Zentrum."), tr("%1 beansprucht Raum im Zentrum.")}).arg(piece(0, Role::Subject));
    case Motif::SupportsAdvance:
        return tr("%1 bereitet den Bauernzug %2 vor.", "%1: piece as subject, %2: move").arg(piece(0, Role::Subject), move());
    case Motif::SeventhRank: return tr("%1 dringt auf die vorletzte Reihe ein.").arg(piece(0, Role::Subject));
    case Motif::OpenFile:
        return tr("%1 besetzt die offene %2-Linie.", "%1: piece as subject, %2: letter of the file")
            .arg(piece(0, Role::Subject), file(0));
    case Motif::HalfOpenFile:
        return tr("%1 stellt sich auf die %2-Linie, auf der kein eigener Bauer im Weg steht.",
                  "%1: piece as subject, %2: letter of the file")
            .arg(piece(0, Role::Subject), file(0));
    case Motif::DoubledRooks:
        return tr("Damit stehen beide Türme von %1 gemeinsam auf der %2-Linie.", "%1: side, %2: letter of the file").arg(player(), file(0));
    case Motif::RookBehindPassedPawn:
        return tr("%1 stellt sich hinter den Freibauern auf %2, dort stehen Türme am besten.", "%1: rook as subject, %2: square")
            .arg(piece(0, Role::Subject), square(1));
    case Motif::AimsAtKing:
        return tr("%1 zielt auf die Felder um %2.", "%1: piece as subject, %2: king as object").arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::CentralKnight: return tr("%1 steht stark im Zentrum.").arg(piece(0, Role::Subject));
    case Motif::PawnStorm:
        return tr("%1 rückt gegen %2 vor.", "%1: pawn as subject, %2: king as object").arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::Preparation: return tr("Der Zug bereitet %1 vor.", "%1: move").arg(move());
    case Motif::OpenedLines:
        return reason_.pieces.size() == 2
            ? tr("Der Bauernzug öffnet den Weg für %1.").arg(piece(1, Role::Object))
            : tr("Der Bauernzug öffnet den Weg für %1 und %2.", "%1 and %2: pieces as object").arg(piece(1, Role::Object), piece(2, Role::Object));
    case Motif::PawnLever:
        return tr("%1 fordert %2 heraus.", "%1: pawn as subject, %2: pawn as object").arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::CenterControl:
        return tr("%1 kontrolliert das Zentrumsfeld %2.", "%1: pawn as subject, %2: square")
            .arg(piece(0, Role::Subject), squareName(*reason_.square));
    case Motif::CoversPiece:
        return tr("%1 deckt jetzt %2.", "%1: piece as subject, %2: own piece without protection until now, as object")
            .arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::Route:
        return tr("%1 ist auf dem Weg nach %2.", "%1: piece without its square as subject, %2: square")
            .arg(alone(0, Role::Subject), squareName(*reason_.square));
    case Motif::ConnectedRooks: return tr("Damit sind die Türme auf der Grundreihe verbunden und decken sich gegenseitig.");
    case Motif::TakenSquare:
        return tr("%1 nimmt %2 das Feld %3.", "%1: pawn as subject, %2: piece as indirect object, %3: square")
            .arg(piece(0, Role::Subject), piece(1, Role::Recipient), squareName(*reason_.square));
    case Motif::EscapeSquare:
        return tr("%1 bekommt auf %2 ein Fluchtfeld gegen ein Matt auf der Grundreihe.", "%1: king as subject, %2: square")
            .arg(piece(0, Role::Subject), squareName(*reason_.square));
    case Motif::Plan:
        return tr("Auf %1 folgt am besten %2.", "%1: reply of the opponent, %2: next move").arg(move(), name_(*reason_.followUp));
    case Motif::PlainMove: return plainMove();
    case Motif::WeakenedKing: return tr("Der Bauernzug öffnet den Weg zum König und macht %1 erst möglich.", "%1: move").arg(move());
    case Motif::LostCastling:
        return tr("%1 darf nun nicht mehr rochieren und muss den König anders in Sicherheit bringen.").arg(player());
    case Motif::LostTime:
        return tr("%1 zieht erneut, während noch %2 Leichtfiguren (Springer und Läufer) auf ihren Ausgangsfeldern stehen.",
                  "%1: piece as subject, %2: number as a word, always at least two", reason_.number)
            .arg(piece(0, Role::Subject), number());
    case Motif::DoubledPawns:
        return tr("Nach %1 stehen zwei Bauern von %2 hintereinander auf der %3-Linie und können sich nicht gegenseitig decken.",
                  "%1: move, %2: side, %3: letter of the file")
            .arg(move(), player(), file(0));
    case Motif::WorseStanding: return worseStanding();
    case Motif::PreventsCapture: break; // Has its place in the sentence about the better move.
    }
    return {};
}

QString Sentence::continued() const
{
    const QString pronoun = piecePronoun(reason_.pieces[0].piece.type);
    switch (reason_.motif) {
    case Motif::Pin:
        return tr("Zugleich fesselt %1 %2, denn dahinter steht %3.",
                  "%1: pronoun as subject, %2: pinned piece as object, %3: piece behind it as subject")
            .arg(pronoun, piece(1, Role::Object), piece(2, Role::Subject));
    case Motif::Threat: return tr("Dabei greift %1 %2 an.", "%1: pronoun as subject, %2: piece as object").arg(pronoun, piece(1, Role::Object));
    case Motif::AttacksPinnedPiece:
        return tr("Dabei greift %1 %2 an, eine gefesselte Figur.", "%1: pronoun as subject, %2: piece as object")
            .arg(pronoun, piece(1, Role::Object));
    case Motif::DoubleThreat:
        return tr("Dabei greift %1 %2 und %3 an.", "%1: pronoun as subject, %2 and %3: pieces as object")
            .arg(pronoun, piece(1, Role::Object), piece(2, Role::Object));
    case Motif::Protection:
        return tr("Zugleich deckt %1 %2.", "%1: pronoun as subject, %2: piece as object").arg(pronoun, piece(1, Role::Object));
    case Motif::BlockedAttack:
        return tr("Zugleich stellt %1 sich schützend zwischen %2 und %3.",
                  "%1: pronoun as subject, %2: attacker as object, %3: own piece as object")
            .arg(pronoun, piece(1, Role::Object), piece(2, Role::Object));
    case Motif::Check: return tr("Dabei gibt %1 Schach.", "%1: pronoun as subject").arg(pronoun);
    case Motif::Development: return tr("Zugleich ist %1 damit entwickelt.", "%1: pronoun as subject").arg(pronoun);
    case Motif::SupportsAdvance:
        return tr("Zugleich bereitet %1 den Bauernzug %2 vor.", "%1: pronoun as subject, %2: move").arg(pronoun, move());
    case Motif::CentralKnight: return tr("Zugleich steht %1 stark im Zentrum.", "%1: pronoun as subject").arg(pronoun);
    case Motif::AimsAtKing:
        return tr("Zugleich zielt %1 auf die Felder um %2.", "%1: pronoun as subject, %2: king as object").arg(pronoun, piece(1, Role::Object));
    case Motif::PawnLever:
        return tr("Zugleich fordert %1 %2 heraus.", "%1: pronoun as subject, %2: pawn as object").arg(pronoun, piece(1, Role::Object));
    case Motif::PawnStorm:
        return tr("Zugleich rückt %1 gegen %2 vor.", "%1: pronoun as subject, %2: king as object").arg(pronoun, piece(1, Role::Object));
    case Motif::TakenSquare:
        return tr("Zugleich nimmt %1 %2 das Feld %3.", "%1: pronoun as subject, %2: piece as indirect object, %3: square")
            .arg(pronoun, piece(1, Role::Recipient), squareName(*reason_.square));
    case Motif::StopsPassedPawn:
        return tr("Zugleich stellt %1 sich dem Freibauern auf %2 in den Weg.", "%1: pronoun as subject, %2: square").arg(pronoun, square(1));
    case Motif::CoversPiece:
        return tr("Zugleich deckt %1 jetzt %2.", "%1: pronoun as subject, %2: piece as object").arg(pronoun, piece(1, Role::Object));
    case Motif::OpenFile:
        return tr("Zugleich besetzt %1 die offene %2-Linie.", "%1: pronoun as subject, %2: letter of the file").arg(pronoun, file(0));
    case Motif::SeventhRank: return tr("Zugleich dringt %1 auf die vorletzte Reihe ein.", "%1: pronoun as subject").arg(pronoun);
    case Motif::CenterPawn: return tr("Zugleich besetzt %1 das Zentrum.", "%1: pronoun as subject").arg(pronoun);
    case Motif::CenterControl:
        return tr("Zugleich kontrolliert %1 das Zentrumsfeld %2.", "%1: pronoun as subject, %2: square")
            .arg(pronoun, squareName(*reason_.square));
    case Motif::LostTime:
        return tr("Damit zieht %1 erneut, während noch %2 Leichtfiguren (Springer und Läufer) auf ihren Ausgangsfeldern stehen.",
                  "%1: pronoun as subject, %2: number as a word, always at least two", reason_.number)
            .arg(pronoun, number());
    default: return {};
    }
}

QString Sentence::fork() const
{
    const core::PieceType type = reason_.pieces[0].piece.type;
    const bool classic = type == core::PieceType::Knight || type == core::PieceType::Pawn;
    return (classic ? tr("Mit einer Gabel greift %1 %2 und %3 an und gewinnt %4.",
                         "%1: piece as subject, %2 and %3: pieces as object, %4: won pieces as object")
                    : tr("Mit einem Doppelangriff bedroht %1 %2 und %3 und gewinnt %4.",
                         "%1: piece as subject, %2 and %3: pieces as object, %4: won pieces as object"))
        .arg(piece(0, Role::Subject), piece(2, Role::Object), piece(1, Role::Object), material());
}

QString Sentence::sacrifice() const
{
    const QString offered = piece(0, Role::Object);
    if (reason_.number > 0)
        return tr("%1 opfert %2, um den König mattzusetzen.", "%1: side, %2: piece as object").arg(player(), offered);
    switch (reason_.after) {
    case Standing::Won:
        return tr("%1 opfert %2 und steht auch dann auf Gewinn, wenn %3 annimmt.", "%1: side, %2: piece as object, %3: other side")
            .arg(player(), offered, opponent());
    case Standing::Better:
        return tr("%1 opfert %2 und steht auch dann besser, wenn %3 annimmt.", "%1: side, %2: piece as object, %3: other side")
            .arg(player(), offered, opponent());
    default: return tr("%1 opfert %2 und hält damit das Gleichgewicht.", "%1: side, %2: piece as object").arg(player(), offered);
    }
}

QString Sentence::onlyGoodMove() const
{
    if (reason_.before >= reason_.after)
        return tr("Jeder andere Zug wäre deutlich schwächer gewesen.");
    switch (reason_.after) {
    case Standing::Won: return tr("Nur mit diesem Zug steht %1 auf Gewinn.").arg(player());
    case Standing::Better: return tr("Nur mit diesem Zug steht %1 besser.").arg(player());
    default: return tr("Nur dieser Zug hält das Gleichgewicht.");
    }
}

QString Sentence::recapture() const
{
    if (evensMaterial()) {
        return tr("%1 schlägt auf %2 zurück, das Material ist wieder ausgeglichen.",
                  "%1: piece without its square as subject, %2: square")
            .arg(alone(0, Role::Subject), square(0));
    }
    return tr("%1 schlägt auf %2 zurück.", "%1: piece without its square as subject, %2: square").arg(alone(0, Role::Subject), square(0));
}

QString Sentence::trade() const
{
    const core::PieceType own = reason_.pieces[0].piece.type;
    const core::PieceType other = reason_.pieces[1].piece.type;
    if (own == other)
        return tr("%1 tauscht %2.", "%1: side, %2: the queens, the rooks and so on as object").arg(player(), bothPieces(own));
    return tr("%1 tauscht %2 gegen %3.", "%1: side, %2: own piece as object, %3: piece of the opponent as object")
        .arg(player(), pieceAlone(own, Role::Object), pieceAlone(other, Role::Object));
}

// Short, because there is nothing special to say. Several variants, so that a series of king moves does not repeat
// itself.
QString Sentence::plainMove() const
{
    const bool isLost = reason_.after == Standing::Lost;
    const QString reply = reason_.move ? move() : QString();
    const QString next = reason_.followUp ? name_(*reason_.followUp) : QString();
    // Two pawns can take on the same square, but "after axb5 comes axb5" helps nobody.
    if (reply.isEmpty() || (!isLost && (next.isEmpty() || moveName(*reason_.move) == moveName(*reason_.followUp))))
        return tr("Ein ruhiger Zug.");
    switch (reason_.after) {
    case Standing::Won:
        return choose({tr("%1 steht auf Gewinn, auf %2 folgt am besten %3.", "%1: side, %2: reply of the opponent, %3: next move"),
                       tr("%1 bleibt auf der Gewinnstraße, nach %2 geht es mit %3 weiter.", "%1: side, %2: reply of the opponent, %3: next move"),
                       tr("Der Zug genügt %1 zum Gewinn, die beste Antwort auf %2 ist dann %3.", "%1: side, %2: reply of the opponent, %3: next move")})
            .arg(player(), reply, next);
    case Standing::Better:
        return choose({tr("%1 steht besser, auf %2 folgt am besten %3.", "%1: side, %2: reply of the opponent, %3: next move"),
                       tr("%1 bleibt im Vorteil, nach %2 geht es mit %3 weiter.", "%1: side, %2: reply of the opponent, %3: next move")})
            .arg(player(), reply, next);
    case Standing::Equal:
        return choose({tr("Ein ruhiger Zug, auf %1 folgt am besten %2.", "%1: reply of the opponent, %2: next move"),
                       tr("Der Zug hält das Gleichgewicht, nach %1 geht es mit %2 weiter.", "%1: reply of the opponent, %2: next move")})
            .arg(reply, next);
    case Standing::Worse:
        return choose({tr("%1 steht besser, auf %2 folgt am besten %3.", "%1: other side, %2: its best move, %3: answer to it"),
                       tr("%1 hat noch Vorteil, nach %2 geht es am besten mit %3 weiter.", "%1: other side, %2: its best move, %3: answer to it")})
            .arg(opponent(), reply, next);
    case Standing::Lost:
        return choose({tr("%1 steht auf Gewinn und setzt am besten mit %2 fort.", "%1: other side, %2: its best move"),
                       tr("%1 gewinnt diese Stellung, der stärkste Zug ist jetzt %2.", "%1: other side, %2: its best move"),
                       tr("An der Gewinnstellung von %1 ändert der Zug nichts mehr, stark ist jetzt %2.", "%1: other side, %2: its best move")})
            .arg(opponent(), reply);
    }
    return {};
}

QString Sentence::standing() const
{
    switch (reason_.after) {
    case Standing::Won: return choose({tr("%1 steht auf Gewinn."), tr("%1 bleibt auf der Gewinnstraße.")}).arg(player());
    case Standing::Better: return choose({tr("%1 steht besser."), tr("%1 bleibt im Vorteil.")}).arg(player());
    case Standing::Equal: return choose({tr("Ein ruhiger Zug."), tr("Der Zug hält das Gleichgewicht.")});
    case Standing::Worse: return choose({tr("%1 steht besser."), tr("%1 hat noch Vorteil.")}).arg(opponent());
    case Standing::Lost:
        return choose({tr("%1 steht auf Gewinn."), tr("An der Gewinnstellung von %1 ändert der Zug nichts mehr.")}).arg(opponent());
    }
    return {};
}

QString Sentence::worseStanding() const
{
    // Without a reply, the game is over.
    if (!reason_.move) {
        return reason_.before == Standing::Won ? tr("Damit ist der Gewinn weg.")
                                               : tr("Damit vergibt %1 einen Teil der eigenen Chancen.").arg(player());
    }
    if (reason_.before == reason_.after) {
        switch (reason_.after) {
        case Standing::Won:
        case Standing::Better:
            return tr("Der Vorteil von %1 wird kleiner, am besten antwortet %2 mit %3.", "%1: side, %2: other side, %3: move")
                .arg(player(), opponent(), move());
        case Standing::Equal:
            return tr("Das macht es %1 etwas leichter, die beste Antwort ist %2.", "%1: other side, %2: move").arg(opponent(), move());
        case Standing::Worse:
        case Standing::Lost:
            return tr("Die Lage von %1 wird noch schwieriger, am besten antwortet %2 mit %3.", "%1: side, %2: other side, %3: move")
                .arg(player(), opponent(), move());
        }
    }
    switch (reason_.after) {
    case Standing::Won: break; // cannot be worse than before
    case Standing::Better:
        return tr("%1 stand auf Gewinn und behält nur einen Vorteil, am besten antwortet %2 mit %3.", "%1: side, %2: other side, %3: move")
            .arg(player(), opponent(), move());
    case Standing::Equal:
        return reason_.before == Standing::Won
            ? tr("Damit ist der Gewinn weg, nach %1 ist die Stellung ausgeglichen.", "%1: reply of the opponent").arg(move())
            : tr("Damit ist der Vorteil von %1 weg, am besten antwortet %2 mit %3.", "%1: side, %2: other side, %3: move")
                  .arg(player(), opponent(), move());
    case Standing::Worse:
        return tr("Danach steht %1 besser, am stärksten ist jetzt %2.", "%1: other side, %2: its best move").arg(opponent(), move());
    case Standing::Lost:
        return tr("Danach steht %1 auf Gewinn, am stärksten ist jetzt %2.", "%1: other side, %2: its best move").arg(opponent(), move());
    }
    return {};
}

} // namespace

QString reasonText(const core::Reason &reason, int variant, const core::Reason *previous, MoveNaming name)
{
    const Sentence sentence(reason, variant, name);
    if (previous && !previous->pieces.empty() && !reason.pieces.empty() && previous->pieces[0] == reason.pieces[0]) {
        if (const QString text = sentence.continued(); !text.isEmpty())
            return asSentence(text);
    }
    return asSentence(sentence.text());
}

QString standingText(const core::Reason &plainMove, int variant, MoveNaming name)
{
    return Sentence(plainMove, variant, name).standing();
}
