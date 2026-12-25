// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/protocol/json_format.h"

#include "room/access/nickname.h"
#include "room/protocol/fields.h"

#include <QJsonDocument>

#include <limits>
#include <utility>

namespace room {

namespace {

// By the rule of 75 moves, no game is longer.
constexpr int kMostMoves = 18'000;
constexpr int kMostGames = 1'000'000; // in one room
constexpr qint64 kLongestTime = 366LL * 24 * 60 * 60 * 1000; // a year
constexpr qint64 kMostChecks = std::numeric_limits<qint32>::max();

template<typename Value>
struct Name
{
    Value value;
    const char16_t *text;
};

constexpr Name<core::Color> kColors[] = {{core::Color::White, u"white"}, {core::Color::Black, u"black"}};

constexpr Name<EndReason> kEndReasons[] = {
    {EndReason::Checkmate, u"checkmate"},
    {EndReason::Stalemate, u"stalemate"},
    {EndReason::InsufficientMaterial, u"insufficientMaterial"},
    {EndReason::SeventyFiveMoves, u"seventyFiveMoves"},
    {EndReason::FivefoldRepetition, u"fivefoldRepetition"},
    {EndReason::FiftyMoves, u"fiftyMoves"},
    {EndReason::ThreefoldRepetition, u"threefoldRepetition"},
    {EndReason::DrawAgreement, u"drawAgreement"},
    {EndReason::Resignation, u"resignation"},
    {EndReason::Time, u"time"},
    {EndReason::Abandoned, u"abandoned"},
    {EndReason::Aborted, u"aborted"},
};

constexpr Name<Refusal> kRefusals[] = {
    {Refusal::WrongSecret, u"wrongSecret"},
    {Refusal::TooManyAttempts, u"tooManyAttempts"},
    {Refusal::RoomFull, u"roomFull"},
    {Refusal::InvalidName, u"invalidName"},
    {Refusal::SeatLost, u"seatLost"},
    {Refusal::Replaced, u"replaced"},
    {Refusal::InvalidMessage, u"invalidMessage"},
    {Refusal::RoomClosed, u"roomClosed"},
};

template<typename Value, std::size_t size>
QString nameOf(Value value, const Name<Value> (&names)[size])
{
    for (const Name<Value> &name : names) {
        if (name.value == value)
            return QString::fromUtf16(name.text);
    }
    Q_UNREACHABLE_RETURN({});
}

template<typename Value, std::size_t size>
Value readName(Fields &fields, QStringView field, const Name<Value> (&names)[size])
{
    const QString text = fields.text(field);
    for (const Name<Value> &name : names) {
        if (text == QStringView(name.text))
            return name.value;
    }
    fields.fail();
    return names[0].value;
}

milliseconds readTime(Fields &fields, QStringView field)
{
    return milliseconds(fields.number(field, 0, kLongestTime));
}

// ---- Parts of messages

QJsonObject toJson(const TimeControl &control)
{
    return {{"initial", qint64(control.initial.count())}, {"increment", qint64(control.increment.count())}};
}

std::optional<TimeControl> readTimeControl(Fields &fields, QStringView field)
{
    if (!fields.has(field))
        return std::nullopt;
    Fields part(fields.value(field));
    const milliseconds initial = readTime(part, u"initial");
    const TimeControl control{initial, readTime(part, u"increment")};
    if (!part.isComplete() || !isValid(control))
        fields.fail();
    return control;
}

QJsonArray toJson(const ClockTimes &clock)
{
    return {qint64(clock[0].count()), qint64(clock[1].count())};
}

std::vector<milliseconds> readTimes(Fields &fields, QStringView field)
{
    std::vector<milliseconds> times;
    const QJsonArray list = fields.list(field);
    if (list.size() > kMostMoves)
        fields.fail();
    for (const QJsonValue &entry : list) {
        const qint64 time = entry.toInteger(-1);
        if (time < 0 || time > kLongestTime)
            fields.fail();
        times.push_back(milliseconds(time));
    }
    return times;
}

std::optional<ClockTimes> readClock(Fields &fields, QStringView field)
{
    if (!fields.has(field))
        return std::nullopt;
    const std::vector<milliseconds> times = readTimes(fields, field);
    if (times.size() == 2)
        return ClockTimes{times[0], times[1]};
    fields.fail();
    return std::nullopt;
}

QJsonValue toJson(const std::optional<PlayerState> &player)
{
    if (!player)
        return QJsonValue::Null;
    QJsonObject object{{"name", player->name}, {"rematch", player->wantsRematch}, {"played", player->hasPlayed}};
    if (player->away)
        object[u"away"] = qint64(player->away->count());
    return object;
}

std::array<std::optional<PlayerState>, 2> readPlayers(Fields &fields, QStringView field)
{
    std::array<std::optional<PlayerState>, 2> players;
    const QJsonArray list = fields.list(field);
    if (list.size() != 2) {
        fields.fail();
        return players;
    }
    for (std::size_t seat = 0; seat < 2; ++seat) {
        const QJsonValue entry = list[static_cast<qsizetype>(seat)];
        if (entry.isNull())
            continue;
        Fields part(entry);
        PlayerState player{part.text(u"name")};
        player.wantsRematch = part.flag(u"rematch");
        if (part.has(u"played"))
            player.hasPlayed = part.flag(u"played");
        if (part.has(u"away"))
            player.away = readTime(part, u"away");
        if (!part.isComplete() || !isNickname(player.name))
            fields.fail();
        players[seat] = player;
    }
    return players;
}

QJsonObject toJson(const GameEnd &end)
{
    QJsonObject object{{"reason", nameOf(end.reason, kEndReasons)}};
    if (end.loser)
        object[u"loser"] = nameOf(*end.loser, kColors);
    return object;
}

QJsonObject toJson(const GameState &game)
{
    QJsonArray moves;
    for (const std::string &move : game.moves)
        moves.append(QString::fromStdString(move));
    QJsonObject object{{"number", game.number}, {"white", game.white}, {"from", game.from}, {"moves", moves},
                       {"names", QJsonArray{game.names[0], game.names[1]}}};
    if (game.clock) {
        QJsonArray left;
        for (const milliseconds time : game.left)
            left.append(qint64(time.count()));
        object[u"left"] = left;
        object[u"clock"] = toJson(*game.clock);
    }
    if (game.drawOffer)
        object[u"drawOffer"] = nameOf(*game.drawOffer, kColors);
    if (game.end)
        object[u"end"] = toJson(*game.end);
    return object;
}

std::optional<GameState> readGame(Fields &fields, QStringView field)
{
    if (!fields.has(field))
        return std::nullopt;
    Fields part(fields.value(field));
    GameState game;
    game.number = static_cast<int>(part.number(u"number", 1, kMostGames));
    game.white = static_cast<int>(part.number(u"white", 0, 1));
    game.from = static_cast<int>(part.number(u"from", 0, kMostMoves));
    const QJsonArray moves = part.list(u"moves");
    if (moves.size() > kMostMoves)
        part.fail();
    for (const QJsonValue &move : moves) {
        // Not a string gives an empty text. That is no move either.
        game.moves.push_back(move.toString().left(6).toStdString());
    }
    const QJsonArray names = part.list(u"names");
    game.names = {names.at(0).toString(), names.at(1).toString()};
    if (names.size() != 2 || !isNickname(game.names[0]) || !isNickname(game.names[1]))
        part.fail();
    game.clock = readClock(part, u"clock");
    if (game.clock) {
        game.left = readTimes(part, u"left");
        if (game.left.size() != game.moves.size())
            part.fail();
    }
    if (part.has(u"drawOffer"))
        game.drawOffer = readName(part, u"drawOffer", kColors);
    if (part.has(u"end")) {
        Fields end(part.value(u"end"));
        game.end = GameEnd{readName(end, u"reason", kEndReasons)};
        if (end.has(u"loser"))
            game.end->loser = readName(end, u"loser", kColors);
        if (!end.isComplete())
            part.fail();
    }
    if (!part.isComplete())
        fields.fail();
    return game;
}

struct Counter
{
    const char16_t *name;
    int PlayerChecks::*value;
};

constexpr Counter kCounters[] = {
    {u"answered", &PlayerChecks::answered},
    {u"late", &PlayerChecks::late},
    {u"missing", &PlayerChecks::missing},
    {u"invalidAnswers", &PlayerChecks::invalidAnswers},
    {u"differentGame", &PlayerChecks::differentGame},
    {u"differentClock", &PlayerChecks::differentClock},
    {u"analysisUnlocked", &PlayerChecks::analysisUnlocked},
    {u"timesInBackground", &PlayerChecks::timesInBackground},
};

QJsonObject toJson(const PlayerChecks &checks)
{
    QJsonObject object{{"timeInBackground", qint64(checks.timeInBackground.count())}};
    for (const Counter &counter : kCounters)
        object[QStringView(counter.name)] = checks.*counter.value;
    return object;
}

PlayerChecks readChecks(Fields &fields, QStringView field)
{
    Fields part(fields.value(field));
    PlayerChecks checks;
    checks.timeInBackground = readTime(part, u"timeInBackground");
    for (const Counter &counter : kCounters)
        checks.*counter.value = static_cast<int>(part.number(counter.name, 0, kMostChecks));
    if (!part.isComplete())
        fields.fail();
    return checks;
}

// ---- Parts of the presentation

QJsonArray toJson(const std::vector<std::string> &moves)
{
    QJsonArray list;
    for (const std::string &move : moves)
        list.append(QString::fromStdString(move));
    return list;
}

// Whether they are legal is a question of the game, see fits().
std::vector<std::string> readMoves(Fields &fields, QStringView field, int most)
{
    std::vector<std::string> moves;
    const QJsonArray list = fields.list(field);
    if (list.size() > most) {
        fields.fail();
        return moves;
    }
    for (const QJsonValue &move : list) {
        if (!move.isString() || move.toString().size() > 5)
            fields.fail();
        moves.push_back(move.toString().left(5).toStdString());
    }
    return moves;
}

QJsonArray toJson(const std::vector<Mark> &marks)
{
    QJsonArray list;
    for (const Mark &mark : marks)
        list.append(QJsonArray{mark.from, mark.to, mark.color});
    return list;
}

std::vector<Mark> readMarks(Fields &fields, QStringView field)
{
    std::vector<Mark> marks;
    const QJsonArray list = fields.list(field);
    if (list.size() > kMostMarks) {
        fields.fail();
        return marks;
    }
    for (const QJsonValue &entry : list) {
        const QJsonArray parts = entry.toArray();
        const auto part = [&](qsizetype index, int largest) {
            const qint64 number = parts.at(index).toInteger(-1);
            if (number < 0 || number > largest)
                fields.fail();
            return static_cast<int>(number);
        };
        if (!entry.isArray() || parts.size() != 3)
            fields.fail();
        marks.push_back({part(0, 63), part(1, 63), part(2, kMarkColors - 1)});
    }
    return marks;
}

QJsonObject toJson(const SharedView &view)
{
    return {{"ply", view.ply}, {"line", toJson(view.line)}, {"squares", toJson(view.squares)},
            {"arrows", toJson(view.arrows)}};
}

SharedView readView(Fields &fields, QStringView field)
{
    Fields part(fields.value(field));
    SharedView view;
    view.ply = static_cast<int>(part.number(u"ply", 0, kMostMoves));
    view.line = readMoves(part, u"line", kLongestSharedLine);
    view.squares = readMarks(part, u"squares");
    view.arrows = readMarks(part, u"arrows");
    if (!part.isComplete())
        fields.fail();
    return view;
}

QJsonObject toJson(const SharedScore &score)
{
    QJsonObject object{{"value", score.value}};
    if (score.isMate)
        object[u"mate"] = score.whiteMates ? QStringLiteral("white") : QStringLiteral("black");
    return object;
}

SharedScore readScore(Fields &fields, QStringView field)
{
    Fields part(fields.value(field));
    SharedScore score;
    score.isMate = part.has(u"mate");
    if (score.isMate) {
        score.whiteMates = readName(part, u"mate", kColors) == core::Color::White;
        score.value = static_cast<int>(part.number(u"value", 0, kLongestMate));
    } else {
        score.value = static_cast<int>(part.number(u"value", -kHighestCentipawns, kHighestCentipawns));
    }
    if (!part.isComplete())
        fields.fail();
    return score;
}

QJsonObject toJson(const SharedEvaluation &evaluation)
{
    QJsonArray variations;
    for (const SharedVariation &variation : evaluation.variations)
        variations.append(QJsonObject{{"score", toJson(variation.score)}, {"moves", toJson(variation.moves)}});
    return {{"ply", evaluation.ply}, {"line", toJson(evaluation.line)}, {"game", evaluation.forGame},
            {"depth", evaluation.depth}, {"variations", variations}};
}

SharedEvaluation readEvaluation(Fields &fields, const QJsonValue &value)
{
    Fields part(value);
    SharedEvaluation evaluation;
    evaluation.ply = static_cast<int>(part.number(u"ply", 0, kMostMoves));
    evaluation.line = readMoves(part, u"line", kLongestSharedLine);
    evaluation.forGame = part.flag(u"game");
    evaluation.depth = static_cast<int>(part.number(u"depth", 0, kDeepestSearch));
    const QJsonArray variations = part.list(u"variations");
    if (variations.isEmpty() || variations.size() > kMostSharedVariations)
        part.fail();
    for (qsizetype i = 0; i < variations.size() && i < kMostSharedVariations; ++i) {
        Fields variation(variations[i]);
        SharedVariation shared{readScore(variation, u"score")};
        shared.moves = readMoves(variation, u"moves", kLongestSharedVariation);
        if (!variation.isComplete())
            part.fail();
        evaluation.variations.push_back(std::move(shared));
    }
    if (!part.isComplete())
        fields.fail();
    return evaluation;
}

QJsonObject toJson(const PresentationInfo &info)
{
    return {{"white", info.white}, {"black", info.black}, {"result", info.result}, {"date", info.date}};
}

std::optional<PresentationInfo> readInfo(Fields &fields, QStringView field)
{
    if (!fields.has(field))
        return std::nullopt;
    Fields part(fields.value(field));
    PresentationInfo info;
    info.white = part.text(u"white");
    info.black = part.text(u"black");
    info.result = part.text(u"result");
    info.date = part.text(u"date");
    if (!part.isComplete() || !isValid(info))
        fields.fail();
    return info;
}

// ---- Messages. Every type has a name, toJson() and, if it has fields, a read function.

QByteArray write(const char16_t *type, QJsonObject object)
{
    object[u"type"] = QString::fromUtf16(type);
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

QByteArray write(const Alive &) { return write(u"alive", {}); }
QByteArray write(const Resign &) { return write(u"resign", {}); }
QByteArray write(const AgreeToDraw &) { return write(u"agreeToDraw", {}); }
QByteArray write(const DeclineDraw &) { return write(u"declineDraw", {}); }
QByteArray write(const ClaimDraw &) { return write(u"claimDraw", {}); }
QByteArray write(const AgreeToRematch &) { return write(u"agreeToRematch", {}); }
QByteArray write(const Leave &) { return write(u"leave", {}); }

QByteArray write(const StartPresentation &) { return write(u"startPresentation", {}); }
QByteArray write(const EndPresentation &) { return write(u"endPresentation", {}); }
QByteArray write(const TakeControl &take) { return write(u"takeControl", {{"epoch", take.epoch}}); }
QByteArray write(const HandOver &handOver) { return write(u"handOver", {{"epoch", handOver.epoch}}); }
QByteArray write(const SetPaused &paused) { return write(u"paused", {{"paused", paused.paused}}); }
QByteArray write(const ShowView &show) { return write(u"view", {{"view", toJson(show.view)}}); }

QByteArray write(const ShareEvaluations &share)
{
    QJsonArray list;
    for (const SharedEvaluation &evaluation : share.evaluations)
        list.append(toJson(evaluation));
    return write(u"evaluations", {{"evaluations", list}});
}

ShareEvaluations readEvaluations(Fields &fields)
{
    ShareEvaluations share;
    const QJsonArray list = fields.list(u"evaluations");
    if (list.isEmpty() || list.size() > kMostEvaluationsPerMessage) {
        fields.fail();
        return share;
    }
    for (const QJsonValue &entry : list)
        share.evaluations.push_back(readEvaluation(fields, entry));
    return share;
}

QByteArray write(const PresentationState &state)
{
    QJsonObject object{{"active", state.active}, {"leader", state.leader}, {"source", state.source},
                       {"epoch", state.epoch}, {"audience", state.audience}};
    if (state.endedBy)
        object[u"endedBy"] = *state.endedBy;
    return write(u"presentation", object);
}

PresentationState readPresentationState(Fields &fields)
{
    PresentationState state;
    state.active = fields.flag(u"active");
    state.leader = static_cast<int>(fields.number(u"leader", 0, 1));
    state.source = static_cast<int>(fields.number(u"source", 0, 1));
    state.epoch = static_cast<int>(fields.number(u"epoch", 0, std::numeric_limits<int>::max()));
    state.audience = static_cast<int>(fields.number(u"audience", 0, std::numeric_limits<int>::max()));
    if (fields.has(u"endedBy"))
        state.endedBy = static_cast<int>(fields.number(u"endedBy", 0, 1));
    return state;
}

QByteArray write(const PresentedGame &game) { return write(u"presentedGame", {{"pgn", game.pgn}}); }

PresentedGame readPresentedGameMessage(Fields &fields)
{
    const QString pgn = fields.text(u"pgn");
    if (pgn.size() > kLongestPresentedGame)
        fields.fail();
    return {pgn};
}

QByteArray write(const Join &join)
{
    QJsonObject object{{"secret", QString::fromLatin1(join.secret)}, {"name", join.name}};
    if (!join.token.isEmpty())
        object[u"token"] = QString::fromLatin1(join.token);
    return write(u"join", object);
}

Join readJoin(Fields &fields)
{
    Join join{fields.secret(u"secret"), fields.text(u"name")};
    if (fields.has(u"token"))
        join.token = fields.secret(u"token");
    return join;
}

QByteArray write(const MakeMove &move)
{
    return write(u"move", {{"number", move.number}, {"uci", QString::fromStdString(move.uci)}});
}

MakeMove readMove(Fields &fields)
{
    const int number = static_cast<int>(fields.number(u"number", 0, kMostMoves));
    return {number, fields.text(u"uci").left(6).toStdString()};
}

QByteArray write(const CheckAnswer &answer)
{
    QJsonObject object{{"nonce", QString::fromLatin1(answer.nonce)},
                       {"moves", answer.moves},
                       {"digest", QString::fromLatin1(answer.digest)},
                       {"locked", answer.analysisLocked},
                       {"timesInBackground", answer.timesInBackground},
                       {"timeInBackground", qint64(answer.timeInBackground.count())}};
    if (answer.clock)
        object[u"clock"] = toJson(*answer.clock);
    return write(u"answer", object);
}

CheckAnswer readAnswer(Fields &fields)
{
    CheckAnswer answer{fields.secret(u"nonce")};
    answer.moves = static_cast<int>(fields.number(u"moves", 0, kMostMoves));
    answer.digest = fields.text(u"digest").toLatin1();
    answer.clock = readClock(fields, u"clock");
    answer.analysisLocked = fields.flag(u"locked");
    answer.timesInBackground = static_cast<int>(fields.number(u"timesInBackground", 0, kMostChecks));
    answer.timeInBackground = readTime(fields, u"timeInBackground");
    return fields.isComplete() ? answer : CheckAnswer{};
}

QByteArray write(const CheckQuestion &question)
{
    return write(u"question", {{"nonce", QString::fromLatin1(question.nonce)}});
}

CheckQuestion readQuestion(Fields &fields)
{
    const CheckQuestion question{fields.secret(u"nonce")};
    return fields.isComplete() ? question : CheckQuestion{};
}

QByteArray write(const FairPlayReport &report)
{
    return write(u"report", {{"white", toJson(report.players[0])}, {"black", toJson(report.players[1])}});
}

FairPlayReport readReport(Fields &fields)
{
    const PlayerChecks white = readChecks(fields, u"white");
    return {{white, readChecks(fields, u"black")}};
}

QByteArray write(const Greeting &greeting)
{
    QJsonObject object{{"version", greeting.version}, {"checks", greeting.fairPlayChecks}};
    if (greeting.timeControl)
        object[u"timeControl"] = toJson(*greeting.timeControl);
    if (greeting.presentation)
        object[u"presentation"] = toJson(*greeting.presentation);
    return write(u"greeting", object);
}

Greeting readGreeting(Fields &fields)
{
    Greeting greeting;
    greeting.version = static_cast<int>(fields.number(u"version", 0, std::numeric_limits<int>::max()));
    greeting.fairPlayChecks = fields.flag(u"checks");
    greeting.timeControl = readTimeControl(fields, u"timeControl");
    greeting.presentation = readInfo(fields, u"presentation");
    return greeting;
}

QByteArray write(const Joined &joined)
{
    return write(u"joined", {{"token", QString::fromLatin1(joined.token)}, {"seat", joined.seat}});
}

Joined readJoined(Fields &fields)
{
    const QByteArray token = fields.secret(u"token");
    return {token, static_cast<int>(fields.number(u"seat", 0, 1))};
}

QByteArray write(const RoomState &state)
{
    QJsonObject object{{"players", QJsonArray{toJson(state.players[0]), toJson(state.players[1])}}};
    if (state.game)
        object[u"game"] = toJson(*state.game);
    return write(u"state", object);
}

RoomState readState(Fields &fields)
{
    RoomState state{readPlayers(fields, u"players")};
    state.game = readGame(fields, u"game");
    return state;
}

QByteArray write(const MoveRejected &rejected)
{
    return write(u"moveRejected", {{"number", rejected.number}});
}

QByteArray write(const Refused &refused)
{
    return write(u"refused", {{"reason", nameOf(refused.reason, kRefusals)}});
}

QJsonValue parse(const QByteArray &bytes, qsizetype limit)
{
    return bytes.size() > limit ? QJsonValue() : QJsonValue(QJsonDocument::fromJson(bytes).object());
}

} // namespace

QByteArray writePlayerMessage(const PlayerMessage &message)
{
    return std::visit([](const auto &content) { return write(content); }, message);
}

QByteArray writeHostMessage(const HostMessage &message)
{
    return std::visit([](const auto &content) { return write(content); }, message);
}

std::optional<PlayerMessage> readPlayerMessage(const QByteArray &bytes)
{
    Fields fields(parse(bytes, kLargestPlayerMessage));
    const QString type = fields.text(u"type");
    if (type == u"answer")
        return readAnswer(fields);
    const auto message = [&]() -> std::optional<PlayerMessage> {
        if (type == u"alive")
            return Alive{};
        if (type == u"join")
            return readJoin(fields);
        if (type == u"move")
            return readMove(fields);
        if (type == u"resign")
            return Resign{};
        if (type == u"agreeToDraw")
            return AgreeToDraw{};
        if (type == u"declineDraw")
            return DeclineDraw{};
        if (type == u"claimDraw")
            return ClaimDraw{};
        if (type == u"agreeToRematch")
            return AgreeToRematch{};
        if (type == u"leave")
            return Leave{};
        if (type == u"startPresentation")
            return StartPresentation{};
        if (type == u"endPresentation")
            return EndPresentation{};
        if (type == u"takeControl")
            return TakeControl{static_cast<int>(fields.number(u"epoch", 0, std::numeric_limits<int>::max()))};
        if (type == u"handOver")
            return HandOver{static_cast<int>(fields.number(u"epoch", 0, std::numeric_limits<int>::max()))};
        if (type == u"view")
            return ShowView{readView(fields, u"view")};
        if (type == u"evaluations")
            return readEvaluations(fields);
        if (type == u"paused")
            return SetPaused{fields.flag(u"paused")};
        return std::nullopt;
    }();
    return fields.isComplete() ? message : std::nullopt;
}

std::optional<HostMessage> readHostMessage(const QByteArray &bytes)
{
    Fields fields(parse(bytes, kLargestHostMessage));
    const QString type = fields.text(u"type");
    if (type == u"question")
        return readQuestion(fields);
    const auto message = [&]() -> std::optional<HostMessage> {
        if (type == u"alive")
            return Alive{};
        if (type == u"report")
            return readReport(fields);
        if (type == u"greeting")
            return readGreeting(fields);
        if (type == u"joined")
            return readJoined(fields);
        if (type == u"state")
            return readState(fields);
        if (type == u"moveRejected")
            return MoveRejected{static_cast<int>(fields.number(u"number", 0, kMostMoves))};
        if (type == u"refused")
            return Refused{readName(fields, u"reason", kRefusals)};
        if (type == u"presentation")
            return readPresentationState(fields);
        if (type == u"presentedGame")
            return readPresentedGameMessage(fields);
        if (type == u"view")
            return ShowView{readView(fields, u"view")};
        if (type == u"evaluations")
            return readEvaluations(fields);
        if (type == u"paused")
            return SetPaused{fields.flag(u"paused")};
        return std::nullopt;
    }();
    if (const auto *greeting = message ? std::get_if<Greeting>(&*message) : nullptr;
        greeting && greeting->version != kProtocolVersion)
        return Greeting{greeting->version};
    return fields.isComplete() ? message : std::nullopt;
}

} // namespace room
