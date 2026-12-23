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
    using enum Color;
    using enum Standing;
    const MoveInPosition mate{positionFrom("6k1/5ppp/8/8/8/8/8/3QK3 w - - 0 1"), {Square::at(3, 0), Square::at(3, 7)}};
    const MoveInPosition next{positionFrom("6k1/5ppp/8/8/8/8/8/3QK3 w - - 0 1"), {Square::at(3, 0), Square::at(3, 6)}};
    const MoveInPosition takesPawn{positionFrom("6k1/3p1ppp/8/8/8/8/8/3QK3 w - - 0 1"), {Square::at(3, 0), Square::at(3, 6)}};
    const MoveInPosition promotion{positionFrom("6k1/P7/8/8/8/8/8/4K3 w - - 0 1"),
                                   {Square::at(0, 6), Square::at(0, 7), PieceType::Queen}};
    const MaterialGain pawn = gainOf(PieceType::Pawn);
    const auto standing = [&](Standing before, Standing after) {
        return reasonWith(Motif::WorseStanding, 0, {.motif = {}, .player = White, .move = mate, .before = before, .after = after});
    };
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
         "Schwarz setzt jetzt in spätestens drei Zügen matt.",
         "Das Matt ist nicht mehr abzuwenden, es dauert höchstens noch drei Züge."},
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
         "Der Zug macht den Weg frei, denn der Turm auf b2 greift jetzt den Turm auf c3 an und gewinnt einen Bauern."},
        {"skewer", reasonWith(Motif::Skewer, 3),
         "Der Turm auf a1 greift den Turm auf b2 an, und wenn die Figur weicht, fällt dahinter der Turm auf c3."},
        {"removed defender", reasonWith(Motif::RemovedDefender, 2, {.motif = {}, .player = White, .material = pawn}),
         "Damit fällt die Figur, die den Turm auf b2 gedeckt hat, und Weiß gewinnt einen Bauern."},
        {"overloaded defender", reasonWith(Motif::OverloadedDefender, 3, {.motif = {}, .player = White, .material = pawn}),
         "Der Turm auf a1 ist überlastet und kann den Turm auf b2 und den Turm auf c3 nicht zugleich decken, deshalb "
         "gewinnt Weiß einen Bauern."},
        {"loose piece", reasonWith(Motif::CapturedLoosePiece, 2, {.motif = {}, .player = White, .material = pawn}),
         "Der Turm auf b2 war nicht gedeckt, Weiß gewinnt einen Bauern."},
        {"material", reasonWith(Motif::MaterialGain, 0, {.motif = {}, .player = Black, .material = {.worth = 2, .bishops = -1, .rooks = 1}}),
         "Schwarz gewinnt dadurch einen Turm für einen Läufer.", "Das bringt Schwarz einen Turm für einen Läufer ein."},
        {"double check", reasonWith(Motif::DoubleCheck, 3),
         "Mit einem Doppelschach greifen der Turm auf a1 und der Turm auf b2 den König zugleich an, er muss ziehen."},
        {"discovered check", reasonWith(Motif::DiscoveredCheck, 3),
         "Der Turm auf a1 macht den Weg frei, dahinter gibt der Turm auf b2 Schach."},
        {"averted mate", reasonWith(Motif::AvertedMate, 0, {.motif = {}, .player = Black, .move = mate}),
         "Der Zug wehrt das drohende Matt durch Dd8# ab.", "Es drohte Matt durch Dd8#, das ist jetzt verhindert."},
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
        {"pin", reasonWith(Motif::Pin, 3), "Der Turm auf a1 fesselt den Turm auf b2, denn dahinter steht der Turm auf c3."},
        {"attack on a pinned piece", reasonWith(Motif::AttacksPinnedPiece, 2),
         "Der Turm auf a1 greift den Turm auf b2 an, eine gefesselte Figur."},
        {"interference", reasonWith(Motif::Interference, 3),
         "Der Turm auf a1 unterbricht die Deckung, der Turm auf b2 schützt den Turm auf c3 nicht mehr."},
        {"two threats", reasonWith(Motif::DoubleThreat, 3), "Der Turm auf a1 greift den Turm auf b2 und den Turm auf c3 an."},
        {"threats of two pieces", reasonWith(Motif::SeveralThreats, 2),
         "Weiß bedroht jetzt den Turm auf a1 und den Turm auf b2 zugleich."},
        {"threat", reasonWith(Motif::Threat, 2), "Der Turm auf a1 greift den Turm auf b2 an.",
         "Der Turm auf a1 nimmt den Turm auf b2 ins Visier."},
        {"threat of a capture", reasonWith(Motif::CaptureThreat, 1, {.motif = {}, .player = White, .move = mate}),
         "Weiß droht jetzt, mit Dd8# den Turm auf a1 zu gewinnen."},
        {"protection", reasonWith(Motif::Protection, 2),
         "Der Turm auf a1 deckt den Turm auf b2 gegen den Angriff."},
        {"blocked attack", reasonWith(Motif::BlockedAttack, 3),
         "Der Turm auf a1 stellt sich schützend zwischen den Turm auf b2 und den Turm auf c3."},
        {"simplifying trade", reasonWith(Motif::SimplifyingTrade, 2),
         "Weiß hat mehr Material und vereinfacht die Stellung durch Abtausch."},
        {"new passed pawn", reasonWith(Motif::NewPassedPawn, 1),
         "Der Turm auf a1 ist jetzt ein Freibauer, den kein gegnerischer Bauer mehr aufhalten kann."},
        {"advanced passed pawn", reasonWith(Motif::AdvancedPassedPawn, 1, {.motif = {}, .player = White, .number = 3}),
         "Der Freibauer auf a1 braucht nur noch drei Züge bis zur Umwandlung."},
        {"passed pawn before its last step", reasonWith(Motif::AdvancedPassedPawn, 1, {.motif = {}, .player = White, .number = 1}),
         "Der Freibauer auf a1 steht direkt vor der Umwandlung."},
        {"center", reasonWith(Motif::CenterPawn, 1), "Der Turm auf a1 besetzt das Zentrum.",
         "Der Turm auf a1 beansprucht Raum im Zentrum."},
        {"one line", reasonWith(Motif::OpenedLines, 2), "Der Bauernzug öffnet den Weg für den Turm auf b2."},
        {"two lines", reasonWith(Motif::OpenedLines, 3), "Der Bauernzug öffnet den Weg für den Turm auf b2 und den Turm auf c3."},
        {"control of the center", reasonWith(Motif::CenterControl, 1, {.motif = {}, .player = White, .square = kC3}),
         "Der Turm auf a1 kontrolliert das Zentrumsfeld c3."},
        {"supported pawn", reasonWith(Motif::KingSupportsPawn, 2), "Der König unterstützt jetzt den Freibauern auf b2."},
        {"active king", reasonWith(Motif::ActiveKing, 1),
         "Im Endspiel ist der König eine starke Figur, hier rückt er näher ans Zentrum."},
        {"seventh rank", reasonWith(Motif::SeventhRank, 1), "Der Turm auf a1 dringt auf die vorletzte Reihe ein."},
        {"open file", reasonWith(Motif::OpenFile, 1), "Der Turm auf a1 besetzt die offene a-Linie."},
        {"half-open file", reasonWith(Motif::HalfOpenFile, 1), "Der Turm auf a1 stellt sich auf die a-Linie, auf der kein eigener Bauer im Weg steht."},
        {"connected rooks", reasonWith(Motif::ConnectedRooks, 2), "Damit sind die Türme auf der Grundreihe verbunden und decken sich gegenseitig."},
        {"taken square", reasonWith(Motif::TakenSquare, 2, {.motif = {}, .player = White, .square = kC3}),
         "Der Turm auf a1 nimmt dem Turm auf b2 das Feld c3."},
        {"escape square", reasonWith(Motif::EscapeSquare, 1, {.motif = {}, .player = White, .square = kC3}),
         "Der Turm auf a1 bekommt auf c3 ein Fluchtfeld gegen ein Matt auf der Grundreihe."},
        {"released pin", reasonWith(Motif::ReleasedPin, 1), "Damit ist der Turm auf a1 nicht mehr gefesselt."},
        {"later gain", reasonWith(Motif::LaterGain, 0, {.motif = {}, .player = White, .move = takesPawn, .material = pawn}),
         "Weiß gewinnt kurz darauf mit Dxd7 einen Bauern."},
        {"later gain in several steps",
         reasonWith(Motif::LaterGain, 0, {.motif = {}, .player = White, .move = takesPawn, .material = gainOf(PieceType::Rook)}),
         "Kurz darauf folgt Dxd7, und unterm Strich gewinnt Weiß einen Turm."},
        {"later promotion", reasonWith(Motif::LaterGain, 0, {.motif = {}, .player = White, .move = promotion, .material = pawn}),
         "Weiß verwandelt kurz darauf mit a8=D+ einen Bauern."},
        {"later threat of mate", reasonWith(Motif::LaterMateThreat, 0, {.motif = {}, .player = White, .move = next, .followUp = mate}),
         "Bald folgt Dd7 und droht Matt mit Dd8#."},
        {"later threat", reasonWith(Motif::LaterThreat, 2, {.motif = {}, .player = White, .move = mate}),
         "Bald folgt Dd8# mit Angriff auf den Turm auf b2."},
        {"king hunt", reasonWith(Motif::KingHunt, 1, {.motif = {}, .player = Black, .move = mate, .number = 2}),
         "Danach gerät der König von Weiß unter Beschuss: Schwarz gibt mehrmals Schach, zuerst mit Dd8#."},
        {"later loss of castling", reasonWith(Motif::LaterCastlingLoss, 1, {.motif = {}, .player = White, .move = mate}),
         "Nach Dd8# muss der König ziehen, und Schwarz darf nicht mehr rochieren."},
        {"later passed pawn", reasonWith(Motif::LaterPassedPawn, 1, {.motif = {}, .player = Black, .move = mate}),
         "Nach Dd8# hat Schwarz einen Freibauern auf a1, den kein gegnerischer Bauer mehr aufhalten kann."},
        {"only kings and pawns", reasonWith(Motif::LaterPawnEndgame, 0, {.motif = {}, .player = White, .move = mate}),
         "Nach Dd8# sind nur noch Könige und Bauern übrig, und dieses Endspiel ist gut für Weiß."},
        {"invading king", reasonWith(Motif::KingInvades, 1),
         "Danach dringt der König von Weiß bis a1 vor, im Endspiel ist er eine starke Figur."},
        {"more development", reasonWith(Motif::MoreDevelopment, 0, {.motif = {}, .player = White, .number = 3}),
         "Weiß hat danach mehr Figuren im Spiel, bei Schwarz stehen noch drei Leichtfiguren (Springer und Läufer) auf ihren Ausgangsfeldern."},
        {"gained time", reasonWith(Motif::GainedTime, 0, {.motif = {}, .player = White, .move = mate, .number = 2}),
         "Weiß gewinnt danach Zeit: Schwarz muss zwei Mal eine angegriffene Figur retten, zuerst nach Dd8#."},
        {"offered pawn", reasonWith(Motif::OfferedPawn, 1), "Weiß bietet den Turm auf a1 als Opfer an."},
        {"piece before a passed pawn", reasonWith(Motif::StopsPassedPawn, 2),
         "Der Turm auf a1 stellt sich dem Freibauern auf b2 in den Weg."},
        {"king and pawn", reasonWith(Motif::KingHeadsForPawn, 2), "Der König macht sich auf den Weg zum Bauern auf b2."},
        {"opposition", reasonWith(Motif::Opposition, 2),
         "Die Könige stehen sich direkt gegenüber und Schwarz muss ausweichen, das nennt man Opposition."},
        {"castling next", reasonWith(Motif::PreparesCastling), "Damit kann Weiß als Nächstes rochieren."},
        {"supported advance", reasonWith(Motif::SupportsAdvance, 1, {.motif = {}, .player = White, .move = mate}),
         "Der Turm auf a1 bereitet den Bauernzug Dd8# vor."},
        {"doubled rooks", reasonWith(Motif::DoubledRooks, 2), "Damit stehen beide Türme von Weiß gemeinsam auf der a-Linie."},
        {"rook behind a passed pawn", reasonWith(Motif::RookBehindPassedPawn, 2),
         "Der Turm auf a1 stellt sich hinter den Freibauern auf b2, dort stehen Türme am besten."},
        {"aim at the king", reasonWith(Motif::AimsAtKing, 2), "Der Turm auf a1 zielt auf die Felder um den Turm auf b2."},
        {"knight in the center", reasonWith(Motif::CentralKnight, 1), "Der Turm auf a1 steht stark im Zentrum."},
        {"pawn storm", reasonWith(Motif::PawnStorm, 2), "Der Turm auf a1 rückt gegen den Turm auf b2 vor."},
        {"preparation", reasonWith(Motif::Preparation, 0, {.motif = {}, .player = White, .move = mate}), "Der Zug bereitet Dd8# vor."},
        {"lever", reasonWith(Motif::PawnLever, 2), "Der Turm auf a1 fordert den Turm auf b2 heraus."},
        {"covered piece", reasonWith(Motif::CoversPiece, 2), "Der Turm auf a1 deckt jetzt den Turm auf b2."},
        {"plan", reasonWith(Motif::Plan, 0, {.motif = {}, .player = White, .move = mate, .followUp = next}),
         "Auf Dd8# folgt am besten Dd7."},
        {"quiet move", reasonWith(Motif::PlainMove), "Ein ruhiger Zug."},
        {"doubled pawns", reasonWith(Motif::DoubledPawns, 2, {.motif = {}, .player = White, .move = mate}),
         "Nach Dd8# stehen zwei Bauern von Weiß hintereinander auf der a-Linie und können sich nicht gegenseitig decken."},
        {"check", reasonWith(Motif::Check, 2), "Der Turm auf a1 gibt Schach."},
        {"weakened king", reasonWith(Motif::WeakenedKing, 2, {.motif = {}, .player = Black, .move = mate}),
         "Der Bauernzug öffnet den Weg zum König und macht Dd8# erst möglich."},
        {"lost castling", reasonWith(Motif::LostCastling, 1),
         "Weiß darf nun nicht mehr rochieren und muss den König anders in Sicherheit bringen."},
        {"lost time", reasonWith(Motif::LostTime, 1, {.motif = {}, .player = White, .number = 3}),
         "Der Turm auf a1 zieht erneut, während noch drei Leichtfiguren (Springer und Läufer) auf ihren Ausgangsfeldern stehen."},
        {"won to better", standing(Won, Better), "Weiß stand auf Gewinn und behält nur einen Vorteil, am besten antwortet Schwarz mit Dd8#."},
        {"won to equal", standing(Won, Equal), "Damit ist der Gewinn weg, nach Dd8# ist die Stellung ausgeglichen."},
        {"better to equal", standing(Better, Equal), "Damit ist der Vorteil von Weiß weg, am besten antwortet Schwarz mit Dd8#."},
        {"to worse", standing(Better, Worse), "Danach steht Schwarz besser, am stärksten ist jetzt Dd8#."},
        {"to lost", standing(Equal, Lost), "Danach steht Schwarz auf Gewinn, am stärksten ist jetzt Dd8#."},
        {"smaller advantage", standing(Won, Won), "Der Vorteil von Weiß wird kleiner, am besten antwortet Schwarz mit Dd8#."},
        {"still equal", standing(Equal, Equal), "Das macht es Schwarz etwas leichter, die beste Antwort ist Dd8#."},
        {"greater disadvantage", standing(Lost, Lost), "Die Lage von Weiß wird noch schwieriger, am besten antwortet Schwarz mit Dd8#."},
        {"game over instead of a win", reasonWith(Motif::WorseStanding, 0, {.motif = {}, .player = White, .before = Standing::Won}),
         "Damit ist der Gewinn weg."},
        {"game over", reasonWith(Motif::WorseStanding), "Damit vergibt Weiß einen Teil der eigenen Chancen."},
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
    void quietMoves();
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
    for (const auto &[type, text] : {std::pair{PieceType::Pawn, "einen Bauern"}, std::pair{PieceType::Knight, "einen Springer"},
                                     std::pair{PieceType::Bishop, "einen Läufer"}, std::pair{PieceType::Rook, "einen Turm"},
                                     std::pair{PieceType::Queen, "eine Dame"}})
        QCOMPARE(materialText(gainOf(type)), text);
    QCOMPARE(materialText({.worth = 2, .pawns = 2}), "zwei Bauern");
    QCOMPARE(materialText({.worth = 2, .bishops = -1, .rooks = 1}), "einen Turm für einen Läufer");
    QCOMPARE(materialText({.worth = 3, .pawns = 1, .knights = -1, .rooks = 1}), "einen Turm und einen Bauern für einen Springer");
    QCOMPARE(materialText({.worth = 1, .pawns = 4, .knights = -1}), "vier Bauern für einen Springer");
    QCOMPARE(numberWord(2), "zwei");
    QCOMPARE(numberWord(12), "zwölf");
    QCOMPARE(numberWord(13), "13");
    QCOMPARE(materialText({.worth = 9, .pawns = 1, .bishops = 1, .rooks = 1}), "einen Turm, einen Läufer und einen Bauern");
    QCOMPARE(materialText({.worth = 2}), "Material");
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
        reason.motif = Motif::Route;
        QCOMPARE(reasonText(reason, 0), QStringLiteral("%1 ist auf dem Weg nach a1.").arg(subject));
        reason.motif = Motif::EscapedAttack;
        QCOMPARE(reasonText(reason, 0), QStringLiteral("%1 angegriffene %2 weicht nach b2 aus.").arg(subject.split(u' ')[0], subject.split(u' ')[1]));
        const Reason fork{.motif = Motif::Fork, .player = Color::White,
                          .pieces = {{{Color::White, own}, kA1}, {{Color::Black, PieceType::Rook}, kB2},
                                     {{Color::Black, PieceType::King}, kC3}},
                          .material = gainOf(PieceType::Rook)};
        const bool classic = own == PieceType::Pawn || own == PieceType::Knight;
        QCOMPARE(reasonText(fork, 0),
                 (classic ? QStringLiteral("Mit einer Gabel greift %1 auf a1 den König auf c3 und den Turm auf b2 an und gewinnt einen Turm.")
                          : QStringLiteral("Mit einem Doppelangriff bedroht %1 auf a1 den König auf c3 und den Turm auf b2 und gewinnt einen Turm."))
                     .arg(forms.nominative));
    }
    // The offer names both pieces at once.
    const std::pair<PieceType, const char *> offers[] = {{PieceType::Knight, "der Springer"}, {PieceType::Bishop, "der Läufer"},
                                                         {PieceType::Rook, "der Türme"}, {PieceType::Queen, "der Damen"}};
    for (const auto &[type, text] : offers) {
        const Reason offer{.motif = Motif::TradeOffer, .player = Color::White,
                           .pieces = {{{Color::White, type}, kA1}, {{Color::Black, type}, kB2}}};
        QCOMPARE(reasonText(offer, 0), QStringLiteral("Weiß bietet den Tausch %1 an.").arg(text));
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

// Quiet moves name the next moves instead of repeating the score, and a series of them varies.
void TestReasonText::quietMoves()
{
    const MoveInPosition reply{positionFrom("6k1/5ppp/8/8/8/8/8/3QK3 w - - 0 1"), {Square::at(3, 0), Square::at(3, 6)}};
    const MoveInPosition next{reply.position, {Square::at(3, 0), Square::at(3, 5)}};
    Reason reason{.motif = Motif::PlainMove, .player = Color::White, .pieces = {{{Color::White, PieceType::King}, kA1}}, .move = reply,
                  .followUp = next};
    for (const Standing standing : {Standing::Lost, Standing::Worse, Standing::Equal, Standing::Better, Standing::Won}) {
        reason.after = standing;
        QSet<QString> texts;
        for (int variant = 0; variant < 6; ++variant) {
            const QString text = reasonText(reason, variant);
            QVERIFY2(text.contains("Dd7") && !text.contains(u'%'), qPrintable(text));
            // In a lost position, only the plan of the opponent is of interest.
            QCOMPARE(text.contains("Dd6"), standing != Standing::Lost);
            texts.insert(text);
            // Before a sentence about the next move, only the standing remains.
            const QString shorter = standingText(reason, variant);
            QVERIFY2(shorter.endsWith(u'.') && !shorter.contains("Dd7") && !shorter.contains(u'%'), qPrintable(shorter));
        }
        QVERIFY(texts.size() >= 2);
        QVERIFY(standingText(reason, 0) != standingText(reason, 1));
    }
    reason.followUp.reset();
    QCOMPARE(reasonText(reason, 0), "Ein ruhiger Zug.");
    reason.after = Standing::Lost;
    QCOMPARE(reasonText(reason, 0), "Schwarz steht auf Gewinn und setzt am besten mit Dd7 fort.");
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
        QCOMPARE(text(Motif::Pin), QStringLiteral("Zugleich fesselt %1 den Turm auf b2, denn dahinter steht der König auf c3.").arg(pronoun));
        QCOMPARE(text(Motif::AttacksPinnedPiece),
                 QStringLiteral("Dabei greift %1 den Turm auf b2 an, eine gefesselte Figur.").arg(pronoun));
        QCOMPARE(text(Motif::Protection), QStringLiteral("Zugleich deckt %1 den Turm auf b2.").arg(pronoun));
        QCOMPARE(text(Motif::BlockedAttack),
                 QStringLiteral("Zugleich stellt %1 sich schützend zwischen den Turm auf b2 und den König auf c3.").arg(pronoun));
        QCOMPARE(text(Motif::Check), QStringLiteral("Dabei gibt %1 Schach.").arg(pronoun));
        QCOMPARE(text(Motif::Development), QStringLiteral("Zugleich ist %1 damit entwickelt.").arg(pronoun));
        QCOMPARE(text(Motif::OpenFile), QStringLiteral("Zugleich besetzt %1 die offene a-Linie.").arg(pronoun));
        QCOMPARE(text(Motif::SeventhRank), QStringLiteral("Zugleich dringt %1 auf die vorletzte Reihe ein.").arg(pronoun));
        QCOMPARE(text(Motif::CenterPawn), QStringLiteral("Zugleich besetzt %1 das Zentrum.").arg(pronoun));
        QCOMPARE(text(Motif::CenterControl), QStringLiteral("Zugleich kontrolliert %1 das Zentrumsfeld c3.").arg(pronoun));
        QCOMPARE(text(Motif::LostTime),
                 QStringLiteral("Damit zieht %1 erneut, während noch neun Leichtfiguren (Springer und Läufer) auf ihren Ausgangsfeldern stehen.").arg(pronoun));
        QCOMPARE(text(Motif::CentralKnight), QStringLiteral("Zugleich steht %1 stark im Zentrum.").arg(pronoun));
        QCOMPARE(text(Motif::AimsAtKing), QStringLiteral("Zugleich zielt %1 auf die Felder um den Turm auf b2.").arg(pronoun));
        QCOMPARE(text(Motif::PawnLever), QStringLiteral("Zugleich fordert %1 den Turm auf b2 heraus.").arg(pronoun));
        QCOMPARE(text(Motif::PawnStorm), QStringLiteral("Zugleich rückt %1 gegen den Turm auf b2 vor.").arg(pronoun));
        QCOMPARE(text(Motif::TakenSquare), QStringLiteral("Zugleich nimmt %1 dem Turm auf b2 das Feld c3.").arg(pronoun));
        QCOMPARE(text(Motif::StopsPassedPawn), QStringLiteral("Zugleich stellt %1 sich dem Freibauern auf b2 in den Weg.").arg(pronoun));
        QCOMPARE(text(Motif::CoversPiece), QStringLiteral("Zugleich deckt %1 jetzt den Turm auf b2.").arg(pronoun));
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
                              Motif::Development, Motif::EscapedAttack, Motif::Route, Motif::TradeOffer, Motif::Fork, Motif::Promotion})
        tested.insert(static_cast<int>(motif));
    // All of them, except for the last one, which is part of the sentence about the better move.
    QCOMPARE(tested.size(), static_cast<int>(Motif::PreventsCapture));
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
        if (text == "%1 fesselt %2, denn dahinter steht %3.")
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
