// SPDX-License-Identifier: GPL-3.0-or-later
// Grammar of every sentence. The expected ones below are written with rooks, whose forms differ in every case.
// The same sentence with other pieces follows from the table of forms.
#include "coach/noun_phrase.h"
#include "coach/reason_text.h"
#include "core/notation/fen.h"

#include <QSet>
#include <QTest>
#include <QTranslator>
#include <QtMath>

using namespace core;

namespace {

constexpr Square kA1 = Square::at(0, 0);
constexpr Square kB2 = Square::at(1, 1);
constexpr Square kC3 = Square::at(2, 2);

constexpr PieceType kAllTypes[] = {PieceType::Pawn, PieceType::Knight, PieceType::Bishop,
                                   PieceType::Rook, PieceType::Queen,  PieceType::King};

struct Forms
{
    const char *nominative;
    const char *accusative;
    const char *dative;
    const char *pronoun;
};

Forms formsOf(PieceType type)
{
    switch (type) {
    case PieceType::Pawn: return {"der Bauer", "den Bauern", "dem Bauern", "er"};
    case PieceType::Knight: return {"der Springer", "den Springer", "dem Springer", "er"};
    case PieceType::Bishop: return {"der Läufer", "den Läufer", "dem Läufer", "er"};
    case PieceType::Rook: return {"der Turm", "den Turm", "dem Turm", "er"};
    case PieceType::Queen: return {"die Dame", "die Dame", "der Dame", "sie"};
    case PieceType::King: return {"der König", "den König", "dem König", "er"};
    }
    return {};
}

// Turns a sentence about rooks into the same one about other pieces. The square tells which piece is meant.
QString withPieces(QString text, const std::vector<PlacedPiece> &pieces)
{
    const Forms rook = formsOf(PieceType::Rook);
    for (const PlacedPiece &placed : pieces) {
        const QString square = QStringLiteral(" auf ") + squareName(placed.square);
        const Forms forms = formsOf(placed.piece.type);
        text.replace(asSentence(rook.nominative) + square, asSentence(forms.nominative) + square);
        text.replace(rook.nominative + square, forms.nominative + square);
        text.replace(rook.accusative + square, forms.accusative + square);
        text.replace(rook.dative + square, forms.dative + square);
    }
    return text;
}

Position positionFrom(const char *fen)
{
    return *readFen(fen).position;
}

// The first two sentences for the motif, one per variant
struct Expected
{
    const char *name;
    Reason reason;
    const char *text;
    const char *other = nullptr; // second variant
};

Reason reasonWith(Motif motif, int pieces = 0, Reason more = {.motif = Motif::PlainMove, .player = Color::White})
{
    constexpr Piece white{Color::White, PieceType::Rook};
    constexpr Piece black{Color::Black, PieceType::Rook};
    const std::vector<PlacedPiece> all{{white, kA1}, {black, kB2}, {black, kC3}};
    more.motif = motif;
    more.pieces.assign(all.begin(), all.begin() + pieces);
    return more;
}

std::vector<Expected> expectations()
{
    using Amount = MaterialGain::Amount;
    using enum Color;
    using enum Standing;
    const MoveInPosition mate{positionFrom("6k1/5ppp/8/8/8/8/8/3QK3 w - - 0 1"), {Square::at(3, 0), Square::at(3, 7)}};
    const MaterialGain pawn{Amount::Pawn, 1};
    return {
        {"mate", reasonWith(Motif::Checkmate, 2), "Der Turm auf a1 setzt den Turm auf b2 matt.",
         "Das ist matt, denn der Turm auf a1 greift den Turm auf b2 an und es gibt keinen Ausweg mehr."},
        {"back-rank mate", reasonWith(Motif::BackRankMate, 2),
         "Der Turm auf a1 setzt auf der Grundreihe matt, weil die eigenen Figuren dem Turm auf b2 den Fluchtweg versperren."},
        {"stalemate", reasonWith(Motif::Stalemate), "Patt: Schwarz hat keinen legalen Zug mehr, die Partie endet remis."},
        {"material draw", reasonWith(Motif::InsufficientMaterial),
         "Remis: Mit dem verbliebenen Material kann keine Seite mehr mattsetzen."},
        {"repetition", reasonWith(Motif::RepeatedPosition),
         "Remis durch Stellungswiederholung: Diese Stellung stand schon mindestens zweimal auf dem Brett."},
        {"75 moves", reasonWith(Motif::MovesWithoutProgress),
         "Remis: Seit 75 Zügen wurde weder geschlagen noch ein Bauer gezogen."},
        {"mate in one", reasonWith(Motif::ForcedMate, 0, {.motif = {}, .player = White, .number = 1}),
         "Das Matt im nächsten Zug ist nicht mehr zu verhindern."},
        {"mate in three", reasonWith(Motif::ForcedMate, 0, {.motif = {}, .player = Black, .number = 3}),
         "Schwarz setzt jetzt in spätestens 3 Zügen matt.",
         "Das Matt ist nicht mehr abzuwenden, es dauert höchstens noch 3 Züge."},
        {"winning sacrifice", reasonWith(Motif::Sacrifice, 1, {.motif = {}, .player = White, .after = Won}),
         "Weiß opfert den Turm auf a1 und steht auch dann auf Gewinn, wenn Schwarz annimmt."},
        {"good sacrifice", reasonWith(Motif::Sacrifice, 1, {.motif = {}, .player = Black, .after = Better}),
         "Schwarz opfert den Turm auf a1 und steht auch dann besser, wenn Weiß annimmt."},
        {"even sacrifice", reasonWith(Motif::Sacrifice, 1, {.motif = {}, .player = White, .after = Equal}),
         "Weiß opfert den Turm auf a1 und hält damit das Gleichgewicht."},
        {"mating sacrifice", reasonWith(Motif::Sacrifice, 1, {.motif = {}, .player = White, .after = Won, .number = 2}),
         "Weiß opfert den Turm auf a1, um den König mattzusetzen."},
        {"only legal move", reasonWith(Motif::OnlyLegalMove), "Weiß hat keinen anderen legalen Zug.",
         "Der Zug ist erzwungen, einen anderen legalen gibt es nicht."},
        {"only winning move", reasonWith(Motif::OnlyGoodMove, 0, {.motif = {}, .player = White, .before = Equal, .after = Won}),
         "Nur mit diesem Zug steht Weiß auf Gewinn."},
        {"only better move", reasonWith(Motif::OnlyGoodMove, 0, {.motif = {}, .player = White, .before = Equal, .after = Better}),
         "Nur mit diesem Zug steht Weiß besser."},
        {"only even move", reasonWith(Motif::OnlyGoodMove, 0, {.motif = {}, .player = White, .before = Worse, .after = Equal}),
         "Nur dieser Zug hält das Gleichgewicht."},
        {"only good move", reasonWith(Motif::OnlyGoodMove, 0, {.motif = {}, .player = White, .before = Won, .after = Won}),
         "Jeder andere Zug wäre deutlich schwächer gewesen."},
        {"discovered attack", reasonWith(Motif::DiscoveredAttack, 3, {.motif = {}, .player = White, .material = pawn}),
         "Durch den Abzugsangriff bedroht der Turm auf b2 den Turm auf c3 und gewinnt einen Bauern."},
        {"skewer", reasonWith(Motif::Skewer, 3),
         "Mit einem Spieß greift der Turm auf a1 den Turm auf b2 an und gewinnt dahinter den Turm auf c3."},
        {"removed defender", reasonWith(Motif::RemovedDefender, 2, {.motif = {}, .player = White, .material = pawn}),
         "Damit fällt die Figur, die den Turm auf b2 gedeckt hat, und Weiß gewinnt einen Bauern."},
        {"overloaded defender", reasonWith(Motif::OverloadedDefender, 3, {.motif = {}, .player = White, .material = pawn}),
         "Der Turm auf a1 ist überlastet und kann den Turm auf b2 und den Turm auf c3 nicht zugleich decken, deshalb "
         "gewinnt Weiß einen Bauern."},
        {"loose piece", reasonWith(Motif::CapturedLoosePiece, 2, {.motif = {}, .player = White, .material = pawn}),
         "Der Turm auf b2 war nicht gedeckt, Weiß gewinnt einen Bauern."},
        {"material", reasonWith(Motif::MaterialGain, 0, {.motif = {}, .player = Black, .material = {Amount::Exchange, 2}}),
         "Schwarz gewinnt dadurch die Qualität.", "Das bringt Schwarz die Qualität ein."},
        {"double check", reasonWith(Motif::DoubleCheck, 3),
         "Mit einem Doppelschach greifen der Turm auf a1 und der Turm auf b2 den König zugleich an, er muss ziehen."},
        {"discovered check", reasonWith(Motif::DiscoveredCheck, 3),
         "Mit einem Abzugsschach macht der Turm auf a1 den Weg für den Turm auf b2 frei."},
        {"averted mate", reasonWith(Motif::AvertedMate, 0, {.motif = {}, .player = Black, .move = mate}),
         "Der Zug wehrt das drohende Matt durch Dd8# ab."},
        {"mate threat", reasonWith(Motif::MateThreat, 0, {.motif = {}, .player = White, .move = mate}),
         "Es droht Matt durch Dd8#.", "Weiß droht, mit Dd8# mattzusetzen."},
        {"king loses castling", reasonWith(Motif::KingLosesCastling, 1),
         "Schwarz muss mit dem König ziehen und darf danach nicht mehr rochieren."},
        {"kingside castling", reasonWith(Motif::KingsideCastling, 2),
         "Mit der kurzen Rochade bringt Weiß den König aus der Mitte und den Turm ins Spiel.",
         "Weiß rochiert kurz, damit verlässt der König die Mitte und der Turm kommt ins Spiel."},
        {"queenside castling", reasonWith(Motif::QueensideCastling, 2),
         "Mit der langen Rochade bringt Weiß den König aus der Mitte und den Turm ins Spiel.",
         "Weiß rochiert lang, damit verlässt der König die Mitte und der Turm kommt ins Spiel."},
        {"check blocked", reasonWith(Motif::CheckBlocked, 2),
         "Der Turm auf a1 stellt sich dazwischen und schirmt den König gegen den Turm auf b2 ab."},
        {"check evaded", reasonWith(Motif::CheckEvaded, 1), "Der König weicht dem Schach aus und geht nach a1."},
        {"pin", reasonWith(Motif::Pin, 3), "Der Turm auf a1 fesselt den Turm auf b2 an den Turm auf c3."},
        {"interference", reasonWith(Motif::Interference, 3),
         "Der Turm auf a1 unterbricht die Deckung, der Turm auf b2 schützt den Turm auf c3 nicht mehr."},
        {"two threats", reasonWith(Motif::DoubleThreat, 3), "Der Turm auf a1 greift den Turm auf b2 und den Turm auf c3 an."},
        {"threats of two pieces", reasonWith(Motif::SeveralThreats, 2),
         "Weiß bedroht jetzt den Turm auf a1 und den Turm auf b2 zugleich."},
        {"threat", reasonWith(Motif::Threat, 2), "Der Turm auf a1 greift den Turm auf b2 an.",
         "Der Turm auf a1 nimmt den Turm auf b2 ins Visier."},
        {"threat of a capture", reasonWith(Motif::CaptureThreat, 1, {.motif = {}, .player = White, .move = mate}),
         "Weiß droht jetzt, mit Dd8# Material zu gewinnen."},
        {"protection", reasonWith(Motif::Protection, 2),
         "Der Turm auf a1 deckt den Turm auf b2 und pariert damit den Angriff."},
        {"blocked attack", reasonWith(Motif::BlockedAttack, 3),
         "Der Turm auf a1 stellt sich zwischen den Turm auf b2 und den Turm auf c3 und pariert damit den Angriff."},
        {"simplifying trade", reasonWith(Motif::SimplifyingTrade, 2),
         "Weiß hat mehr Material und vereinfacht die Stellung durch Abtausch."},
        {"new passed pawn", reasonWith(Motif::NewPassedPawn, 1),
         "Der Turm auf a1 ist jetzt ein Freibauer, den kein gegnerischer Bauer mehr aufhalten kann."},
        {"advanced passed pawn", reasonWith(Motif::AdvancedPassedPawn, 1),
         "Der Turm auf a1 rückt als Freibauer weiter zur Umwandlung vor."},
        {"center", reasonWith(Motif::CenterPawn, 1), "Der Turm auf a1 besetzt das Zentrum.",
         "Der Turm auf a1 beansprucht Raum im Zentrum."},
        {"one line", reasonWith(Motif::OpenedLine, 2), "Der Bauernzug öffnet den Weg für den Turm auf b2."},
        {"two lines", reasonWith(Motif::OpenedLines, 3),
         "Der Bauernzug öffnet den Weg für den Turm auf b2 und den Turm auf c3."},
        {"control of the center", reasonWith(Motif::CenterControl, 1, {.motif = {}, .player = White, .square = kC3}),
         "Der Turm auf a1 kontrolliert das Zentrumsfeld c3."},
        {"space", reasonWith(Motif::WingPawn, 1), "Der Turm auf a1 gewinnt Raum am Damenflügel."},
        {"supported pawn", reasonWith(Motif::KingSupportsPawn, 2), "Der König unterstützt jetzt den Freibauern auf b2."},
        {"active king", reasonWith(Motif::ActiveKing, 1),
         "Im Endspiel ist der König eine starke Figur, hier rückt er näher ans Zentrum."},
        {"seventh rank", reasonWith(Motif::SeventhRank, 1), "Der Turm auf a1 dringt auf die vorletzte Reihe ein."},
        {"open file", reasonWith(Motif::OpenFile, 1), "Der Turm auf a1 besetzt die offene a-Linie."},
        {"half-open file", reasonWith(Motif::HalfOpenFile, 1), "Der Turm auf a1 besetzt die halboffene a-Linie."},
        {"rook behind a pawn", reasonWith(Motif::RookBehindPawn, 2),
         "Der Turm auf a1 stellt sich hinter den Turm auf b2 und unterstützt damit den Vormarsch."},
        {"connected rooks", reasonWith(Motif::ConnectedRooks, 2), "Damit sind die Türme auf der Grundreihe verbunden."},
        {"taken square", reasonWith(Motif::TakenSquare, 2, {.motif = {}, .player = White, .square = kC3}),
         "Der Turm auf a1 nimmt dem Turm auf b2 das Feld c3."},
        {"escape square", reasonWith(Motif::EscapeSquare, 1, {.motif = {}, .player = White, .square = kC3}),
         "Der Turm auf a1 bekommt auf c3 ein Fluchtfeld gegen ein Matt auf der Grundreihe."},
        {"queen trade", reasonWith(Motif::QueenTradeOffer, 2), "Weiß bietet den Tausch der Damen an."},
        {"single reply", reasonWith(Motif::SingleReply, 0, {.motif = {}, .player = Black, .move = mate}),
         "Darauf ist Dd8# der einzige legale Zug von Weiß."},
        {"check", reasonWith(Motif::Check, 2), "Der Turm auf a1 gibt Schach."},
        {"pressure", reasonWith(Motif::Pressure, 2), "Der Turm auf a1 übt Druck auf den Turm auf b2 aus."},
        {"support", reasonWith(Motif::Support, 2), "Der Turm auf a1 unterstützt den Turm auf b2."},
        {"activity", reasonWith(Motif::MoreActivity, 1, {.motif = {}, .player = White, .number = 9, .previousNumber = 0}),
         "Der Turm auf a1 erreicht jetzt 9 statt 0 Felder."},
        {"weakened king", reasonWith(Motif::WeakenedKing, 2, {.motif = {}, .player = Black, .move = mate}),
         "Der Bauernzug öffnet den Weg zum König und macht Dd8# erst möglich."},
        {"lost castling", reasonWith(Motif::LostCastling, 1),
         "Weiß darf nun nicht mehr rochieren und muss den König anders in Sicherheit bringen."},
        {"lost time", reasonWith(Motif::LostTime, 1, {.motif = {}, .player = White, .number = 3}),
         "Der Turm auf a1 zieht erneut, während noch 3 Leichtfiguren auf ihren Ausgangsfeldern warten."},
        {"won to better", reasonWith(Motif::WorseStanding, 0, {.motif = {}, .player = White, .before = Won, .after = Better}),
         "Weiß stand auf Gewinn und behält nur einen Vorteil."},
        {"won to equal", reasonWith(Motif::WorseStanding, 0, {.motif = {}, .player = White, .before = Won, .after = Equal}),
         "Weiß stand auf Gewinn, jetzt ist die Stellung ausgeglichen."},
        {"better to equal", reasonWith(Motif::WorseStanding, 0, {.motif = {}, .player = White, .before = Better, .after = Equal}),
         "Damit gibt Weiß den Vorteil aus der Hand."},
        {"better to worse", reasonWith(Motif::WorseStanding, 0, {.motif = {}, .player = White, .before = Better, .after = Worse}),
         "Damit kippt die Stellung, jetzt steht Schwarz besser."},
        {"equal to worse", reasonWith(Motif::WorseStanding, 0, {.motif = {}, .player = White, .before = Equal, .after = Worse}),
         "Danach steht Schwarz besser."},
        {"won to lost", reasonWith(Motif::WorseStanding, 0, {.motif = {}, .player = White, .before = Won, .after = Lost}),
         "Damit kippt die Stellung, jetzt steht Schwarz auf Gewinn."},
        {"equal to lost", reasonWith(Motif::WorseStanding, 0, {.motif = {}, .player = White, .before = Equal, .after = Lost}),
         "Danach steht Schwarz auf Gewinn."},
        {"smaller advantage", reasonWith(Motif::WorseStanding, 0, {.motif = {}, .player = White, .before = Won, .after = Won}),
         "Damit wird der Vorteil von Weiß kleiner."},
        {"still equal", reasonWith(Motif::WorseStanding, 0, {.motif = {}, .player = White, .before = Equal, .after = Equal}),
         "Das macht es Schwarz leichter."},
        {"greater disadvantage", reasonWith(Motif::WorseStanding, 0, {.motif = {}, .player = White, .before = Lost, .after = Lost}),
         "Damit wird der Nachteil von Weiß noch größer."},
    };
}

} // namespace

class TestReasonText : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QTest::failOnWarning(); } // for example about wrong placeholders
    void nounPhrases();
    void everySentenceWithEveryPiece();
    void sentencesWithoutSquares();
    void pronouns();
    void everyMotifHasASentence();
    void otherLanguages();
};

void TestReasonText::nounPhrases()
{
    for (const PieceType type : kAllTypes) {
        const Forms forms = formsOf(type);
        for (const Color color : {Color::White, Color::Black}) {
            const PlacedPiece placed{{color, type}, kB2};
            QCOMPARE(pieceOnSquare(placed, Role::Subject), forms.nominative + QString(" auf b2"));
            QCOMPARE(pieceOnSquare(placed, Role::Object), forms.accusative + QString(" auf b2"));
            QCOMPARE(pieceOnSquare(placed, Role::Recipient), forms.dative + QString(" auf b2"));
        }
        QCOMPARE(pieceAlone(type, Role::Subject), forms.nominative);
        QCOMPARE(pieceAlone(type, Role::Object), forms.accusative);
        QCOMPARE(piecePronoun(type), forms.pronoun);
    }
    using Amount = MaterialGain::Amount;
    QCOMPARE(materialText({Amount::TwoPawns, 2}), "zwei Bauern");
    QCOMPARE(materialText({Amount::MinorPiece, 3}), "eine Leichtfigur");
    QCOMPARE(materialText({Amount::Rook, 5}), "einen Turm");
    QCOMPARE(materialText({Amount::Queen, 9}), "die Dame");
    QCOMPARE(materialText({Amount::Other, 4}), "Material im Wert von 4 Bauern");
    QCOMPARE(materialText({Amount::Other, 1}), "etwas Material");
}

void TestReasonText::everySentenceWithEveryPiece()
{
    for (const Expected &expected : expectations()) {
        for (int variant = 0; variant < 4; ++variant) {
            const QString text = variant % 2 == 1 && expected.other ? expected.other : expected.text;
            QVERIFY2(reasonText(expected.reason, variant) == text,
                     qPrintable(QStringLiteral("%1: %2").arg(expected.name, reasonText(expected.reason, variant))));
        }
        // Every combination of pieces and colors
        const std::size_t count = expected.reason.pieces.size();
        for (int combination = 0; combination < qPow(12, count); ++combination) {
            Reason reason = expected.reason;
            int rest = combination;
            for (PlacedPiece &placed : reason.pieces) {
                placed.piece = {rest % 2 == 0 ? Color::White : Color::Black, kAllTypes[rest / 2 % 6]};
                rest /= 12;
            }
            const QString text = withPieces(expected.text, reason.pieces);
            QVERIFY2(reasonText(reason, 0) == text, qPrintable(reasonText(reason, 0) + " | " + text));
        }
    }
}

void TestReasonText::sentencesWithoutSquares()
{
    for (const PieceType own : kAllTypes) {
        for (const PieceType other : kAllTypes) {
            const Forms forms = formsOf(own);
            const Forms target = formsOf(other);
            const QString subject = asSentence(forms.nominative);
            Reason reason{.motif = Motif::Capture, .player = Color::White,
                          .pieces = {{{Color::White, own}, kA1}, {{Color::Black, other}, kA1}}};
            QCOMPARE(reasonText(reason, 0), QStringLiteral("%1 schlägt %2 auf a1.").arg(subject, target.accusative));
            reason.previousNumber = -3;
            QCOMPARE(reasonText(reason, 0),
                     QStringLiteral("%1 schlägt %2 auf a1, das Material ist wieder ausgeglichen.").arg(subject, target.accusative));
            reason.motif = Motif::Recapture;
            QCOMPARE(reasonText(reason, 0),
                     QStringLiteral("%1 schlägt auf a1 zurück, das Material ist wieder ausgeglichen.").arg(subject));
            reason.number = 1;
            QCOMPARE(reasonText(reason, 0), QStringLiteral("%1 schlägt auf a1 zurück.").arg(subject));
            reason.motif = Motif::CheckCapturesAttacker;
            QCOMPARE(reasonText(reason, 0),
                     QStringLiteral("%1 schlägt %2 auf a1 und beendet damit das Schach.").arg(subject, target.accusative));
            if (own != other) {
                reason.motif = Motif::Trade;
                QCOMPARE(reasonText(reason, 0), QStringLiteral("Weiß tauscht %1 gegen %2.").arg(forms.accusative, target.accusative));
            }
        }
        const Forms forms = formsOf(own);
        const QString subject = asSentence(forms.nominative);
        Reason reason{.motif = Motif::Development, .player = Color::Black, .pieces = {{{Color::Black, own}, kB2}}, .square = kA1};
        QCOMPARE(reasonText(reason, 0), QStringLiteral("Schwarz entwickelt %1 nach b2.").arg(forms.accusative));
        QCOMPARE(reasonText(reason, 1), QStringLiteral("%1 kommt auf b2 ins Spiel.").arg(subject));
        reason.motif = Motif::EscapedAttack;
        QCOMPARE(reasonText(reason, 0), QStringLiteral("%1 auf a1 war angegriffen und bringt sich auf b2 in Sicherheit.").arg(subject));
        reason.motif = Motif::PlainMove;
        const std::pair<Standing, const char *> endings[] = {
            {Standing::Won, "und Schwarz steht auf Gewinn"}, {Standing::Better, "und Schwarz steht besser"},
            {Standing::Equal, "die Stellung ist ausgeglichen"}, {Standing::Worse, "aber Weiß steht besser"},
            {Standing::Lost, "aber Weiß steht auf Gewinn"}};
        for (const auto &[standing, ending] : endings) {
            reason.after = standing;
            QCOMPARE(reasonText(reason, 0), QStringLiteral("%1 geht nach b2, %2.").arg(subject, ending));
        }
        const Reason fork{.motif = Motif::Fork, .player = Color::White,
                          .pieces = {{{Color::White, own}, kA1}, {{Color::Black, PieceType::Rook}, kB2},
                                     {{Color::Black, PieceType::King}, kC3}},
                          .material = {MaterialGain::Amount::Rook, 5}};
        const bool classic = own == PieceType::Pawn || own == PieceType::Knight;
        QCOMPARE(reasonText(fork, 0),
                 (classic ? QStringLiteral("Mit einer Gabel greift %1 auf a1 den König auf c3 und den Turm auf b2 an und gewinnt einen Turm.")
                          : QStringLiteral("Mit einem Doppelangriff bedroht %1 auf a1 den König auf c3 und den Turm auf b2 und gewinnt einen Turm."))
                     .arg(forms.nominative));
    }
    const std::pair<PieceType, const char *> pairs[] = {{PieceType::Knight, "die Springer"}, {PieceType::Bishop, "die Läufer"},
                                                        {PieceType::Rook, "die Türme"}, {PieceType::Queen, "die Damen"}};
    for (const auto &[type, text] : pairs) {
        const Reason trade{.motif = Motif::Trade, .player = Color::White,
                           .pieces = {{{Color::White, type}, kA1}, {{Color::Black, type}, kA1}}};
        QCOMPARE(reasonText(trade, 0), QStringLiteral("Weiß tauscht %1.").arg(text));
    }
    const std::pair<PieceType, const char *> promotions[] = {{PieceType::Knight, "einen Springer"}, {PieceType::Bishop, "einen Läufer"},
                                                             {PieceType::Rook, "einen Turm"}, {PieceType::Queen, "eine Dame"}};
    for (const auto &[type, text] : promotions) {
        const Reason promotion{.motif = Motif::Promotion, .player = Color::White, .pieces = {{{Color::White, type}, kA1}}};
        QCOMPARE(reasonText(promotion, 0), QStringLiteral("Der Bauer erreicht a1 und verwandelt sich in %1.").arg(text));
    }
}

void TestReasonText::pronouns()
{
    for (const PieceType type : kAllTypes) {
        const PlacedPiece subject{{Color::White, type}, kA1};
        const PlacedPiece rook{{Color::Black, PieceType::Rook}, kB2};
        const PlacedPiece king{{Color::Black, PieceType::King}, kC3};
        const Reason previous{.motif = Motif::Development, .player = Color::White, .pieces = {subject}};
        const auto text = [&](Motif motif) {
            const Reason reason{.motif = motif, .player = Color::White, .pieces = {subject, rook, king}, .square = kC3, .number = 9,
                                .previousNumber = 2};
            return reasonText(reason, 0, &previous);
        };
        const QString pronoun = formsOf(type).pronoun;
        QCOMPARE(text(Motif::Threat), QStringLiteral("Dabei greift %1 den Turm auf b2 an.").arg(pronoun));
        QCOMPARE(text(Motif::DoubleThreat), QStringLiteral("Dabei greift %1 den Turm auf b2 und den König auf c3 an.").arg(pronoun));
        QCOMPARE(text(Motif::Pin), QStringLiteral("Zugleich fesselt %1 den Turm auf b2 an den König auf c3.").arg(pronoun));
        QCOMPARE(text(Motif::Protection), QStringLiteral("Zugleich deckt %1 den Turm auf b2.").arg(pronoun));
        QCOMPARE(text(Motif::BlockedAttack),
                 QStringLiteral("Zugleich stellt %1 sich zwischen den Turm auf b2 und den König auf c3.").arg(pronoun));
        QCOMPARE(text(Motif::Support), QStringLiteral("Zugleich unterstützt %1 den Turm auf b2.").arg(pronoun));
        QCOMPARE(text(Motif::Check), QStringLiteral("Dabei gibt %1 Schach.").arg(pronoun));
        QCOMPARE(text(Motif::Development), QStringLiteral("Zugleich ist %1 damit entwickelt.").arg(pronoun));
        QCOMPARE(text(Motif::OpenFile), QStringLiteral("Zugleich besetzt %1 die offene a-Linie.").arg(pronoun));
        QCOMPARE(text(Motif::HalfOpenFile), QStringLiteral("Zugleich besetzt %1 die halboffene a-Linie.").arg(pronoun));
        QCOMPARE(text(Motif::SeventhRank), QStringLiteral("Zugleich dringt %1 auf die vorletzte Reihe ein.").arg(pronoun));
        QCOMPARE(text(Motif::CenterPawn), QStringLiteral("Zugleich besetzt %1 das Zentrum.").arg(pronoun));
        QCOMPARE(text(Motif::CenterControl), QStringLiteral("Zugleich kontrolliert %1 das Zentrumsfeld c3.").arg(pronoun));
        QCOMPARE(text(Motif::Capture), QStringLiteral("Dabei schlägt %1 den Turm auf b2.").arg(pronoun));
        QCOMPARE(text(Motif::LostTime),
                 QStringLiteral("Damit zieht %1 erneut, während noch 9 Leichtfiguren auf ihren Ausgangsfeldern warten.").arg(pronoun));
        // Another piece keeps its name.
        const Reason other{.motif = Motif::Threat, .player = Color::White, .pieces = {rook, king}};
        QCOMPARE(reasonText(other, 0, &previous), "Der Turm auf b2 greift den König auf c3 an.");
    }
}

void TestReasonText::everyMotifHasASentence()
{
    QSet<int> tested;
    for (const Expected &expected : expectations())
        tested.insert(static_cast<int>(expected.reason.motif));
    for (const Motif motif : {Motif::Capture, Motif::Recapture, Motif::CheckCapturesAttacker, Motif::Trade,
                              Motif::Development, Motif::EscapedAttack, Motif::PlainMove, Motif::Fork, Motif::Promotion})
        tested.insert(static_cast<int>(motif));
    QCOMPARE(tested.size(), static_cast<int>(Motif::WorseStanding) + 1); // the last motif
}

// English needs only one form for every role.
class English : public QTranslator
{
public:
    QString translate(const char *context, const char *source, const char *, int) const override
    {
        const QString text = QString::fromUtf8(source);
        if (qstrcmp(context, "CoachPhrase") == 0) {
            for (const auto &[german, english] : {std::pair{"Springer auf", "the knight on %1"},
                                                  std::pair{"Dame auf", "the queen on %1"},
                                                  std::pair{"Läufer auf", "the bishop on %1"}}) {
                if (text.contains(QString::fromUtf8(german)))
                    return english;
            }
        }
        if (text == "%1 fesselt %2 an %3.")
            return "%2 is pinned to %3 by %1.";
        if (text == "%1 greift %2 und %3 an.")
            return "%1 attacks %2 and %3.";
        return {};
    }
    bool isEmpty() const override { return false; }
};

void TestReasonText::otherLanguages()
{
    English english;
    QCoreApplication::installTranslator(&english);
    const std::vector<PlacedPiece> pieces{{{Color::White, PieceType::Knight}, kA1}, {{Color::Black, PieceType::Queen}, kB2},
                                          {{Color::Black, PieceType::Bishop}, kC3}};
    QCOMPARE(reasonText({.motif = Motif::DoubleThreat, .player = Color::White, .pieces = pieces}, 0),
             "The knight on a1 attacks the queen on b2 and the bishop on c3.");
    // A translation may change the order.
    QCOMPARE(reasonText({.motif = Motif::Pin, .player = Color::White, .pieces = pieces}, 0),
             "The queen on b2 is pinned to the bishop on c3 by the knight on a1.");
    QCoreApplication::removeTranslator(&english);
}

QTEST_GUILESS_MAIN(TestReasonText)
#include "tst_reason_text.moc"
