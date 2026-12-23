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
    Sentence(const core::Reason &reason, int variant) : reason_(reason), variant_(variant) { }

    QString text() const;
    // Empty if there is no special sentence with a pronoun.
    QString continued() const;

private:
    QString piece(int index, Role role) const { return pieceOnSquare(reason_.pieces[index], role); }
    QString alone(int index, Role role) const { return pieceAlone(reason_.pieces[index].piece.type, role); }
    QString square(int index) const { return squareName(reason_.pieces[index].square); }
    QString player() const { return sideName(reason_.player); }
    QString opponent() const { return sideName(opponentOf(reason_)); }
    QString material() const { return materialText(reason_.material); }
    QString move() const { return moveName(*reason_.move); }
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
};

QString Sentence::text() const
{
    switch (reason_.motif) {
    case Motif::Checkmate:
        return choose({tr("%1 setzt %2 matt."), tr("Das ist matt, denn %1 greift %2 an und es gibt keinen Ausweg mehr.")})
            .arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::BackRankMate:
        return tr("%1 setzt auf der Grundreihe matt, weil die eigenen Figuren %2 den Fluchtweg versperren.")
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
            ? tr("%1 setzt jetzt in spätestens %n Zügen matt.", "always at least two", reason_.number).arg(player())
            : tr("Das Matt ist nicht mehr abzuwenden, es dauert höchstens noch %n Züge.", "always at least two", reason_.number);
    case Motif::Sacrifice: return sacrifice();
    case Motif::OnlyLegalMove: 
        return variant_ % 2 == 0 ? tr("%1 hat keinen anderen legalen Zug.").arg(player())
                                 : tr("Der Zug ist erzwungen, einen anderen legalen gibt es nicht.");
    case Motif::OnlyGoodMove: return onlyGoodMove();
    case Motif::Promotion:
        return tr("Der Bauer erreicht %1 und verwandelt sich in %2.")
            .arg(square(0), newPiece(reason_.pieces[0].piece.type));
    case Motif::Fork: return fork();
    case Motif::DiscoveredAttack:
        return tr("Durch den Abzugsangriff bedroht %1 %2 und gewinnt %3.")
            .arg(piece(1, Role::Subject), piece(2, Role::Object), material());
    case Motif::Skewer:
        return tr("Mit einem Spieß greift %1 %2 an und gewinnt dahinter %3.")
            .arg(piece(0, Role::Subject), piece(1, Role::Object), piece(2, Role::Object));
    case Motif::RemovedDefender:
        return tr("Damit fällt die Figur, die %1 gedeckt hat, und %2 gewinnt %3.")
            .arg(piece(1, Role::Object), player(), material());
    case Motif::OverloadedDefender:
        return tr("%1 ist überlastet und kann %2 und %3 nicht zugleich decken, deshalb gewinnt %4 %5.")
            .arg(piece(0, Role::Subject), piece(1, Role::Object), piece(2, Role::Object), player(), material());
    case Motif::CapturedLoosePiece:
        return tr("%1 war nicht gedeckt, %2 gewinnt %3.").arg(piece(1, Role::Subject), player(), material());
    case Motif::MaterialGain:
        return choose({tr("%1 gewinnt dadurch %2."), tr("Das bringt %1 %2 ein.")}).arg(player(), material());
    case Motif::DoubleCheck:
        return tr("Mit einem Doppelschach greifen %1 und %2 den König zugleich an, er muss ziehen.")
            .arg(piece(0, Role::Subject), piece(1, Role::Subject));
    case Motif::DiscoveredCheck:
        return tr("Mit einem Abzugsschach macht %1 den Weg für %2 frei.")
            .arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::AvertedMate: return tr("Der Zug wehrt das drohende Matt durch %1 ab.").arg(move());
    case Motif::MateThreat:
        return variant_ % 2 == 0 ? tr("Es droht Matt durch %1.").arg(move())
                                 : tr("%1 droht, mit %2 mattzusetzen.").arg(player(), move());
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
        return tr("%1 schlägt %2 und beendet damit das Schach.").arg(alone(0, Role::Subject), piece(1, Role::Object));
    case Motif::CheckBlocked:
        return tr("%1 stellt sich dazwischen und schirmt den König gegen %2 ab.")
            .arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::CheckEvaded: return tr("Der König weicht dem Schach aus und geht nach %1.").arg(square(0));
    case Motif::Recapture: return recapture();
    case Motif::Pin:
        return tr("%1 fesselt %2 an %3.")
            .arg(piece(0, Role::Subject), piece(1, Role::Object), piece(2, Role::Object));
    case Motif::Threat:
        return choose({tr("%1 greift %2 an."), tr("%1 nimmt %2 ins Visier.")})
            .arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::CaptureThreat: return tr("%1 droht jetzt, mit %2 Material zu gewinnen.").arg(player(), move());
    case Motif::DoubleThreat:
        return tr("%1 greift %2 und %3 an.")
            .arg(piece(0, Role::Subject), piece(1, Role::Object), piece(2, Role::Object));
    case Motif::EscapedAttack:
        return tr("%1 war angegriffen und bringt sich auf %2 in Sicherheit.")
            .arg(pieceOnSquare({reason_.pieces[0].piece, *reason_.square}, Role::Subject), square(0));
    case Motif::Interference:
        return tr("%1 unterbricht die Deckung, %2 schützt %3 nicht mehr.")
            .arg(piece(0, Role::Subject), piece(1, Role::Subject), piece(2, Role::Object));
    case Motif::SeveralThreats:
        return tr("%1 bedroht jetzt %2 und %3 zugleich.").arg(player(), piece(0, Role::Object), piece(1, Role::Object));
    case Motif::Protection:
        return tr("%1 deckt %2 und pariert damit den Angriff.").arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::BlockedAttack:
        return tr("%1 stellt sich zwischen %2 und %3 und pariert damit den Angriff.")
            .arg(piece(0, Role::Subject), piece(1, Role::Object), piece(2, Role::Object));
    case Motif::SimplifyingTrade: return tr("%1 hat mehr Material und vereinfacht die Stellung durch Abtausch.").arg(player());
    case Motif::Trade: return trade();
    case Motif::NewPassedPawn:
        return tr("%1 ist jetzt ein Freibauer, den kein gegnerischer Bauer mehr aufhalten kann.").arg(piece(0, Role::Subject));
    case Motif::AdvancedPassedPawn: return tr("%1 rückt als Freibauer weiter zur Umwandlung vor.").arg(piece(0, Role::Subject));
    case Motif::Development:
        return variant_ % 2 == 0 ? tr("%1 entwickelt %2 nach %3.").arg(player(), alone(0, Role::Object), square(0))
                                 : tr("%1 kommt auf %2 ins Spiel.").arg(alone(0, Role::Subject), square(0));
    case Motif::CenterPawn:
        return choose({tr("%1 besetzt das Zentrum."), tr("%1 beansprucht Raum im Zentrum.")}).arg(piece(0, Role::Subject));
    case Motif::OpenedLine: return tr("Der Bauernzug öffnet den Weg für %1.").arg(piece(1, Role::Object));
    case Motif::OpenedLines:
        return tr("Der Bauernzug öffnet den Weg für %1 und %2.").arg(piece(1, Role::Object), piece(2, Role::Object));
    case Motif::CenterControl:
        return tr("%1 kontrolliert das Zentrumsfeld %2.").arg(piece(0, Role::Subject), squareName(*reason_.square));
    case Motif::WingPawn:
        return reason_.pieces[0].square.file() < 4 ? tr("%1 gewinnt Raum am Damenflügel.").arg(piece(0, Role::Subject))
                                                   : tr("%1 gewinnt Raum am Königsflügel.").arg(piece(0, Role::Subject));
    case Motif::KingSupportsPawn: return tr("Der König unterstützt jetzt den Freibauern auf %1.").arg(square(1));
    case Motif::ActiveKing: return tr("Im Endspiel ist der König eine starke Figur, hier rückt er näher ans Zentrum.");
    case Motif::SeventhRank: return tr("%1 dringt auf die vorletzte Reihe ein.").arg(piece(0, Role::Subject));
    case Motif::OpenFile: return tr("%1 besetzt die offene %2-Linie.").arg(piece(0, Role::Subject), square(0).first(1));
    case Motif::HalfOpenFile:
        return tr("%1 besetzt die halboffene %2-Linie.").arg(piece(0, Role::Subject), square(0).first(1));
    case Motif::RookBehindPawn:
        return tr("%1 stellt sich hinter %2 und unterstützt damit den Vormarsch.")
            .arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::ConnectedRooks: return tr("Damit sind die Türme auf der Grundreihe verbunden.");
    case Motif::TakenSquare:
        return tr("%1 nimmt %2 das Feld %3.")
            .arg(piece(0, Role::Subject), piece(1, Role::Recipient), squareName(*reason_.square));
    case Motif::EscapeSquare:
        return tr("%1 bekommt auf %2 ein Fluchtfeld gegen ein Matt auf der Grundreihe.")
            .arg(piece(0, Role::Subject), squareName(*reason_.square));
    case Motif::QueenTradeOffer: return tr("%1 bietet den Tausch der Damen an.").arg(player());
    case Motif::SingleReply: return tr("Darauf ist %1 der einzige legale Zug von %2.").arg(move(), opponent());
    case Motif::Capture:
        if (evensMaterial())
            return tr("%1 schlägt %2, das Material ist wieder ausgeglichen.").arg(alone(0, Role::Subject), piece(1, Role::Object));
        return tr("%1 schlägt %2.").arg(alone(0, Role::Subject), piece(1, Role::Object));
    case Motif::Check: return tr("%1 gibt Schach.").arg(piece(0, Role::Subject));
    case Motif::Pressure: return tr("%1 übt Druck auf %2 aus.").arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::Support: return tr("%1 unterstützt %2.").arg(piece(0, Role::Subject), piece(1, Role::Object));
    case Motif::MoreActivity:
        return tr("%1 erreicht jetzt %2 statt %3 Felder.")
            .arg(piece(0, Role::Subject), QString::number(reason_.number), QString::number(reason_.previousNumber));
    case Motif::PlainMove: return plainMove();
    case Motif::WeakenedKing: return tr("Der Bauernzug öffnet den Weg zum König und macht %1 erst möglich.").arg(move());
    case Motif::LostCastling:
        return tr("%1 darf nun nicht mehr rochieren und muss den König anders in Sicherheit bringen.").arg(player());
    case Motif::LostTime:
        return tr("%1 zieht erneut, während noch %n Leichtfiguren auf ihren Ausgangsfeldern warten.", "always at least two", reason_.number)
            .arg(piece(0, Role::Subject));
    case Motif::WorseStanding: return worseStanding();
    }
    return {};
}

QString Sentence::continued() const
{
    const QString pronoun = piecePronoun(reason_.pieces[0].piece.type);
    switch (reason_.motif) {
    case Motif::Pin:
        return tr("Zugleich fesselt %1 %2 an %3.", "%1 is a pronoun").arg(pronoun, piece(1, Role::Object), piece(2, Role::Object));
    case Motif::Threat: return tr("Dabei greift %1 %2 an.", "%1 is a pronoun").arg(pronoun, piece(1, Role::Object));
    case Motif::DoubleThreat:
        return tr("Dabei greift %1 %2 und %3 an.", "%1 is a pronoun").arg(pronoun, piece(1, Role::Object), piece(2, Role::Object));
    case Motif::Protection: return tr("Zugleich deckt %1 %2.", "%1 is a pronoun").arg(pronoun, piece(1, Role::Object));
    case Motif::BlockedAttack:
        return tr("Zugleich stellt %1 sich zwischen %2 und %3.", "%1 is a pronoun")
            .arg(pronoun, piece(1, Role::Object), piece(2, Role::Object));
    case Motif::Support: return tr("Zugleich unterstützt %1 %2.", "%1 is a pronoun").arg(pronoun, piece(1, Role::Object));
    case Motif::Check: return tr("Dabei gibt %1 Schach.", "%1 is a pronoun").arg(pronoun);
    case Motif::Development: return tr("Zugleich ist %1 damit entwickelt.", "%1 is a pronoun").arg(pronoun);
    case Motif::OpenFile:
        return tr("Zugleich besetzt %1 die offene %2-Linie.", "%1 is a pronoun").arg(pronoun, square(0).first(1));
    case Motif::HalfOpenFile:
        return tr("Zugleich besetzt %1 die halboffene %2-Linie.", "%1 is a pronoun").arg(pronoun, square(0).first(1));
    case Motif::SeventhRank: return tr("Zugleich dringt %1 auf die vorletzte Reihe ein.", "%1 is a pronoun").arg(pronoun);
    case Motif::CenterPawn: return tr("Zugleich besetzt %1 das Zentrum.", "%1 is a pronoun").arg(pronoun);
    case Motif::CenterControl:
        return tr("Zugleich kontrolliert %1 das Zentrumsfeld %2.", "%1 is a pronoun").arg(pronoun, squareName(*reason_.square));
    case Motif::Capture: return tr("Dabei schlägt %1 %2.", "%1 is a pronoun").arg(pronoun, piece(1, Role::Object));
    case Motif::LostTime:
        return tr("Damit zieht %1 erneut, während noch %n Leichtfiguren auf ihren Ausgangsfeldern warten.",
                  "%1 is a pronoun, always at least two pieces", reason_.number)
            .arg(pronoun);
    case Motif::MoreActivity:
        return tr("Außerdem erreicht %1 jetzt %2 statt %3 Felder.", "%1 is a pronoun")
            .arg(pronoun, QString::number(reason_.number), QString::number(reason_.previousNumber));
    default: return {};
    }
}

QString Sentence::fork() const
{
    const core::PieceType type = reason_.pieces[0].piece.type;
    const bool classic = type == core::PieceType::Knight || type == core::PieceType::Pawn;
    return (classic ? tr("Mit einer Gabel greift %1 %2 und %3 an und gewinnt %4.")
                    : tr("Mit einem Doppelangriff bedroht %1 %2 und %3 und gewinnt %4."))
        .arg(piece(0, Role::Subject), piece(2, Role::Object), piece(1, Role::Object), material());
}

QString Sentence::sacrifice() const
{
    const QString offered = piece(0, Role::Object);
    if (reason_.number > 0)
        return tr("%1 opfert %2, um den König mattzusetzen.").arg(player(), offered);
    switch (reason_.after) {
    case Standing::Won:
        return tr("%1 opfert %2 und steht auch dann auf Gewinn, wenn %3 annimmt.").arg(player(), offered, opponent());
    case Standing::Better: return tr("%1 opfert %2 und steht auch dann besser, wenn %3 annimmt.").arg(player(), offered, opponent());
    default: return tr("%1 opfert %2 und hält damit das Gleichgewicht.").arg(player(), offered);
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
    if (evensMaterial())
        return tr("%1 schlägt auf %2 zurück, das Material ist wieder ausgeglichen.").arg(alone(0, Role::Subject), square(0));
    return tr("%1 schlägt auf %2 zurück.").arg(alone(0, Role::Subject), square(0));
}

QString Sentence::trade() const
{
    const core::PieceType own = reason_.pieces[0].piece.type;
    const core::PieceType other = reason_.pieces[1].piece.type;
    if (own == other)
        return tr("%1 tauscht %2.").arg(player(), bothPieces(own));
    return tr("%1 tauscht %2 gegen %3.").arg(player(), pieceAlone(own, Role::Object), pieceAlone(other, Role::Object));
}

QString Sentence::plainMove() const
{
    const QString name = alone(0, Role::Subject);
    switch (reason_.after) {
    case Standing::Won: return tr("%1 geht nach %2, und %3 steht auf Gewinn.").arg(name, square(0), player());
    case Standing::Better: return tr("%1 geht nach %2, und %3 steht besser.").arg(name, square(0), player());
    case Standing::Equal: return tr("%1 geht nach %2, die Stellung ist ausgeglichen.").arg(name, square(0));
    case Standing::Worse: return tr("%1 geht nach %2, aber %3 steht besser.").arg(name, square(0), opponent());
    case Standing::Lost: return tr("%1 geht nach %2, aber %3 steht auf Gewinn.").arg(name, square(0), opponent());
    }
    return {};
}

QString Sentence::worseStanding() const
{
    if (reason_.before == reason_.after) {
        switch (reason_.after) {
        case Standing::Won:
        case Standing::Better: return tr("Damit wird der Vorteil von %1 kleiner.").arg(player());
        case Standing::Equal: return tr("Das macht es %1 leichter.").arg(opponent());
        case Standing::Worse:
        case Standing::Lost: return tr("Damit wird der Nachteil von %1 noch größer.").arg(player());
        }
    }
    switch (reason_.after) {
    case Standing::Won: break; // cannot be worse than before
    case Standing::Better: return tr("%1 stand auf Gewinn und behält nur einen Vorteil.").arg(player());
    case Standing::Equal:
        return reason_.before == Standing::Won
            ? tr("%1 stand auf Gewinn, jetzt ist die Stellung ausgeglichen.").arg(player())
            : tr("Damit gibt %1 den Vorteil aus der Hand.").arg(player());
    case Standing::Worse:
        return reason_.before >= Standing::Better ? tr("Damit kippt die Stellung, jetzt steht %1 besser.").arg(opponent())
                                                  : tr("Danach steht %1 besser.").arg(opponent());
    case Standing::Lost:
        return reason_.before >= Standing::Better ? tr("Damit kippt die Stellung, jetzt steht %1 auf Gewinn.").arg(opponent())
                                                  : tr("Danach steht %1 auf Gewinn.").arg(opponent());
    }
    return {};
}

} // namespace

QString reasonText(const core::Reason &reason, int variant, const core::Reason *previous)
{
    const Sentence sentence(reason, variant);
    if (previous && !previous->pieces.empty() && !reason.pieces.empty() && previous->pieces[0] == reason.pieces[0]) {
        if (const QString text = sentence.continued(); !text.isEmpty())
            return asSentence(text);
    }
    return asSentence(sentence.text());
}
