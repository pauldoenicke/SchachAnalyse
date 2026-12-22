// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/notation/pgn_reader.h"

#include "core/notation/clock.h"
#include "core/notation/pgn_tokenizer.h"
#include "core/notation/san.h"

#include <algorithm>
#include <charconv>
#include <optional>
#include <utility>

namespace core {

namespace {

using Kind = PgnToken::Kind;

constexpr int kNovelty = 146; // the NAG that ChessBase and others use for "N"

std::string shortened(const std::string &text)
{
    constexpr std::size_t kMaxLength = 40;
    if (text.size() <= kMaxLength)
        return text;
    std::size_t length = kMaxLength;
    // Do not cut a UTF-8 character in half.
    while (length > 0 && (static_cast<unsigned char>(text[length]) & 0xC0) == 0x80)
        --length;
    return text.substr(0, length);
}

void appendText(std::string &target, const std::string &text)
{
    if (!target.empty() && !text.empty())
        target += ' ';
    target += text;
}

void addComment(Game::Annotation &annotation, const std::string &text)
{
    std::string rest = text;
    if (!annotation.clock)
        annotation.clock = takeClock(rest);
    appendText(annotation.comment, rest);
}

std::optional<Result> resultFromText(std::string_view text)
{
    for (const Result result : {Result::Open, Result::WhiteWins, Result::BlackWins, Result::Draw}) {
        if (text == toText(result))
            return result;
    }
    if (text == "1/2" || text == "½-½")
        return Result::Draw;
    return std::nullopt;
}

bool isStandardChess(std::string_view variant)
{
    std::string name(variant);
    std::transform(name.begin(), name.end(), name.begin(),
                   [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
    // Lichess uses "From Position" for normal chess with a custom starting position.
    for (const std::string_view known : {"", "?", "standard", "chess", "normal", "from position"}) {
        if (name == known)
            return true;
    }
    return false;
}

std::optional<int> nagFromText(std::string_view digits)
{
    int nag = 0;
    const auto [stop, error] = std::from_chars(digits.data(), digits.data() + digits.size(), nag);
    if (error != std::errc() || nag > 255)
        return std::nullopt;
    return nag;
}

std::optional<int> nagFromSymbol(std::string_view symbol)
{
    constexpr std::string_view kSymbols[] = {"!", "?", "!!", "??", "!?", "?!"};
    for (std::size_t i = 0; i < std::size(kSymbols); ++i) {
        if (symbol == kSymbols[i])
            return static_cast<int>(i) + 1;
    }
    return std::nullopt;
}

bool hasLetterOrDigit(std::string_view text)
{
    return std::any_of(text.begin(), text.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    });
}

class Reader
{
public:
    explicit Reader(std::string_view text) : tokenizer_(text) { }

    PgnContent run();

private:
    // An open variation, the lowest level is the main line.
    struct Line
    {
        Game::NodeId last; // The line continues here.
        bool hasMove = false;
        bool lastIsNew = false; // Did this line add its last move, or did it exist before?
        std::string pendingComment; // precedes the first move
        PgnToken start;
    };

    enum class Skip { Nothing, Variation, Game };

    void handle(const PgnToken &token);
    void handleSkipped(const PgnToken &token);
    void handleHeader(const PgnToken &token);
    void handleMalformedHeader(const PgnToken &token);
    void handleComment(const PgnToken &token);
    void handleWord(const PgnToken &token);
    void handleMove(const PgnToken &token, std::string_view san, std::string_view symbol);
    Game::NodeId addMove(const Line &line, const Move &move);
    void addNag(std::optional<int> nag, const PgnToken &token);
    void openVariation(const PgnToken &token);
    void closeVariation();

    void beginGame();
    void beginMoves(const PgnToken &token);
    // marker is the result at the end of the moves, if there is one.
    void endGame(const PgnToken &token, std::optional<Result> marker);
    Result settleResult(const PgnToken &token, std::optional<Result> marker);

    PgnIssue &report(PgnProblem problem, const PgnToken &token, bool gameRejected = false);
    PgnIssue &rejectGame(PgnProblem problem, const PgnToken &token);
    void skipVariation(PgnProblem problem, const PgnToken &token);

    PgnTokenizer tokenizer_;
    PgnContent content_;
    int elements_ = 0;
    int number_ = 0;

    // State of the current game
    bool active_ = false;
    bool inMoves_ = false;
    std::vector<Game::Header> headers_;
    bool tooManyHeaders_ = false;
    std::optional<PgnToken> fen_;
    std::optional<PgnToken> variant_;
    std::optional<Result> headerResult_;
    std::string startComment_;
    Game game_;
    Game::NodeId newestNode_ = Game::kStart;
    std::vector<Line> lines_;
    Skip skip_ = Skip::Nothing;
    std::size_t skippedDepth_ = 0;
    bool lastGameKept_ = false;
};

PgnContent Reader::run()
{
    while (true) {
        const PgnToken token = tokenizer_.next();
        if (token.kind == Kind::End) {
            if (active_)
                endGame(token, std::nullopt);
            return std::move(content_);
        }
        if (elements_ >= kMaxPgnElements) {
            report(PgnProblem::TooManyElements, token, active_);
            return std::move(content_);
        }
        handle(token);
    }
}

void Reader::handle(const PgnToken &token)
{
    switch (token.kind) {
    case Kind::Header:
        handleHeader(token);
        return;
    case Kind::MalformedHeader:
        handleMalformedHeader(token);
        return;
    case Kind::UnclosedComment:
        beginGame();
        beginMoves(token);
        if (skip_ != Skip::Game)
            rejectGame(PgnProblem::UnclosedComment, token);
        return;
    case Kind::Comment:
        if (skip_ == Skip::Nothing)
            handleComment(token);
        return;
    default:
        break;
    }
    // Without headers, a game only begins with a move.
    if (!active_ && (token.kind != Kind::Word || !hasLetterOrDigit(token.text))) {
        if (token.kind != Kind::Result)
            report(PgnProblem::UnknownSymbol, token);
        return;
    }

    beginGame();
    beginMoves(token);
    if (skip_ != Skip::Nothing) {
        handleSkipped(token);
        return;
    }
    switch (token.kind) {
    case Kind::VariationStart:
        openVariation(token);
        break;
    case Kind::VariationEnd:
        if (lines_.size() == 1)
            rejectGame(PgnProblem::UnexpectedVariationEnd, token);
        else
            closeVariation();
        break;
    case Kind::Nag:
        addNag(nagFromText(token.text), token);
        break;
    case Kind::Result:
        if (lines_.size() == 1)
            endGame(token, resultFromText(token.text));
        else
            report(PgnProblem::UnexpectedResult, token);
        break;
    default:
        handleWord(token);
        break;
    }
}

void Reader::handleSkipped(const PgnToken &token)
{
    if (token.kind == Kind::VariationStart) {
        ++skippedDepth_;
    } else if (token.kind == Kind::VariationEnd) {
        if (skippedDepth_ > 0) {
            --skippedDepth_;
        } else if (skip_ == Skip::Variation) {
            skip_ = Skip::Nothing;
            closeVariation();
        }
    } else if (token.kind == Kind::Result && skip_ == Skip::Game && skippedDepth_ == 0) {
        endGame(token, std::nullopt);
    }
}

void Reader::handleHeader(const PgnToken &token)
{
    // A game without any moves can only be recognized by its headers starting over.
    const bool startsAgain = token.name == "Event"
        && std::any_of(headers_.begin(), headers_.end(), [](const auto &header) { return header.name == "Event"; });
    if (active_ && (inMoves_ || startsAgain))
        endGame(token, std::nullopt);
    beginGame();
    ++elements_;

    if (token.name == "Result") {
        headerResult_ = resultFromText(token.text);
        return;
    }
    if (token.name == "FEN") {
        fen_ = token;
        return;
    }
    if (token.name == "SetUp")
        return;
    if (token.name == "Variant")
        variant_ = token;
    if (headers_.size() < kMaxPgnHeaders)
        headers_.push_back({token.name, token.text});
    else if (!std::exchange(tooManyHeaders_, true))
        report(PgnProblem::TooManyHeaders, token);
}

void Reader::handleMalformedHeader(const PgnToken &token)
{
    if (active_ && inMoves_ && token.column == 1 && !token.name.empty())
        endGame(token, std::nullopt);
    beginGame();
    if (skip_ == Skip::Game)
        return;
    // Without the closing bracket, the rest of the line is lost, and with it possibly some moves.
    if (inMoves_ || !token.text.ends_with(']') || token.name == "FEN" || token.name == "Variant")
        rejectGame(PgnProblem::MalformedHeader, token);
    else
        report(PgnProblem::MalformedHeader, token);
}

void Reader::handleComment(const PgnToken &token)
{
    if (!active_ && number_ > 0) {
        // A comment after the result still belongs to the last game.
        if (lastGameKept_) {
            Game &last = content_.games.back();
            addComment(last.annotation(last.mainLine().back()), token.text);
        }
        return;
    }
    if (!inMoves_) {
        appendText(startComment_, token.text);
        return;
    }
    Line &line = lines_.back();
    if (!line.hasMove && lines_.size() > 1) {
        appendText(line.pendingComment, token.text);
        return;
    }
    addComment(game_.annotation(line.last), token.text);
}

void Reader::handleWord(const PgnToken &token)
{
    const std::string_view word = token.text;
    if (word == "e.p." || word == "ep")
        return;
    if (word == "N" && lines_.back().hasMove && !token.afterMoveNumber) {
        addNag(kNovelty, token);
        return;
    }
    // The annotation may follow the move without a space.
    const std::size_t end = word.find_last_not_of("!?") + 1;
    const std::string_view symbol = word.substr(end);
    if (end == 0)
        addNag(nagFromSymbol(symbol), token);
    else if (hasLetterOrDigit(word) || word == "--") // "--" is a null move and never legal.
        handleMove(token, word.substr(0, end), symbol);
    else
        report(PgnProblem::UnknownSymbol, token);
}

void Reader::handleMove(const PgnToken &token, std::string_view san, std::string_view symbol)
{
    Line &line = lines_.back();
    const Position &position = game_.node(line.last).position;
    SanResult read = readSan(position, san);
    std::optional<int> nag = symbol.empty() ? std::nullopt : nagFromSymbol(symbol);
    if (!read.move && symbol.empty() && san.size() > 2 && san.ends_with('N')) {
        // "Nf3N" marks a novelty, but "e8N" is a promotion.
        read = readSan(position, san.substr(0, san.size() - 1));
        nag = kNovelty;
    }
    if (!read.move) {
        const PgnProblem problem = read.error == SanError::Malformed ? PgnProblem::MalformedMove
            : read.error == SanError::Ambiguous ? PgnProblem::AmbiguousMove
                                                : PgnProblem::IllegalMove;
        if (lines_.size() == 1)
            rejectGame(problem, token);
        else
            skipVariation(problem, token);
        return;
    }

    ++elements_;
    line.last = addMove(line, *read.move);
    line.lastIsNew = line.last > newestNode_;
    line.hasMove = true;
    newestNode_ = std::max(newestNode_, line.last);
    Game::Annotation &annotation = game_.annotation(line.last);
    if (game_.node(game_.node(line.last).parent).children.front() == line.last) {
        // Not the first move of a variation, or not any more.
        addComment(annotation, std::exchange(annotation.commentBefore, {}));
        addComment(annotation, std::exchange(line.pendingComment, {}));
    } else {
        appendText(annotation.commentBefore, std::exchange(line.pendingComment, {}));
    }
    if (nag || !symbol.empty())
        addNag(nag, token);
}

Game::NodeId Reader::addMove(const Line &line, const Move &move)
{
    if (lines_.size() == 1)
        return *game_.record(move);
    // Children of a move that is new in this line can only come from variations inside the line.
    // Otherwise an earlier line already runs through this move and stays the continuation.
    return line.lastIsNew ? *game_.extend(line.last, move) : *game_.explore(line.last, move);
}

void Reader::addNag(std::optional<int> nag, const PgnToken &token)
{
    const Line &line = lines_.back();
    if (!nag || !line.hasMove) {
        report(PgnProblem::UnknownSymbol, token);
        return;
    }
    std::vector<int> &nags = game_.annotation(line.last).nags;
    if (std::find(nags.begin(), nags.end(), *nag) == nags.end())
        nags.push_back(*nag);
}

void Reader::openVariation(const PgnToken &token)
{
    const Line &line = lines_.back();
    // Before the first move of the game, writePgn stores analysis of the starting position.
    const bool possible = line.hasMove || lines_.size() == 1;
    lines_.push_back({game_.node(line.last).parent, false, false, {}, token});
    if (!possible)
        skipVariation(PgnProblem::VariationWithoutMove, token);
}

void Reader::closeVariation()
{
    const std::string comment = std::move(lines_.back().pendingComment);
    lines_.pop_back();
    // Some programs put plain comments in parentheses.
    if (lines_.back().hasMove || lines_.size() == 1)
        addComment(game_.annotation(lines_.back().last), comment);
}

void Reader::beginGame()
{
    if (active_)
        return;
    active_ = true;
    inMoves_ = false;
    ++number_;
    ++elements_;
    headers_.clear();
    tooManyHeaders_ = false;
    fen_.reset();
    variant_.reset();
    headerResult_.reset();
    skip_ = Skip::Nothing;
    lines_.clear();
}

void Reader::beginMoves(const PgnToken &token)
{
    if (inMoves_)
        return;
    inMoves_ = true;
    lines_.push_back({Game::kStart, false, false, {}, token});
    if (skip_ == Skip::Game)
        return;
    if (variant_ && !isStandardChess(variant_->text)) {
        rejectGame(PgnProblem::UnsupportedVariant, *variant_);
        return;
    }
    Position start;
    if (fen_) {
        const FenResult read = readFen(fen_->text);
        if (!read.position) {
            rejectGame(PgnProblem::InvalidStartPosition, *fen_).fenError = read.error;
            return;
        }
        start = *read.position;
    }
    game_ = Game(start);
    newestNode_ = Game::kStart;
    for (const Game::Header &header : headers_)
        game_.setHeader(header.name, header.value);
    game_.annotation(Game::kStart).clock = takeClock(startComment_);
    game_.annotation(Game::kStart).comment = std::exchange(startComment_, {});
}

void Reader::endGame(const PgnToken &token, std::optional<Result> marker)
{
    beginMoves(token);
    if (skip_ != Skip::Game && lines_.size() > 1)
        rejectGame(PgnProblem::UnclosedVariation, lines_.back().start);
    lastGameKept_ = skip_ != Skip::Game;
    if (lastGameKept_) {
        game_.setResult(settleResult(token, marker));
        content_.games.push_back(std::move(game_));
    }
    startComment_.clear();
    skip_ = Skip::Nothing;
    active_ = false;
}

Result Reader::settleResult(const PgnToken &token, std::optional<Result> marker)
{
    if (!marker) {
        report(PgnProblem::MissingResult, token);
        return headerResult_.value_or(Result::Open);
    }
    if (headerResult_ && headerResult_ != marker) {
        // Open if in doubt, otherwise the lock for running games could be bypassed.
        report(PgnProblem::ContradictoryResult, token);
        return Result::Open;
    }
    return *marker;
}

PgnIssue &Reader::report(PgnProblem problem, const PgnToken &token, bool gameRejected)
{
    ++elements_;
    const std::string &detail = token.text;
    content_.issues.push_back({problem, gameRejected, active_ ? number_ : 0, token.line, token.column, shortened(detail)});
    return content_.issues.back();
}

PgnIssue &Reader::rejectGame(PgnProblem problem, const PgnToken &token)
{
    // Count open parentheses, so that only a result on the top level ends the game.
    skippedDepth_ = lines_.empty() ? 0 : lines_.size() - 1 + (skip_ == Skip::Variation ? skippedDepth_ : 0);
    skip_ = Skip::Game;
    return report(problem, token, true);
}

void Reader::skipVariation(PgnProblem problem, const PgnToken &token)
{
    skip_ = Skip::Variation;
    skippedDepth_ = 0;
    report(problem, token);
}

} // namespace

PgnContent readPgn(std::string_view text)
{
    if (text.size() > kMaxPgnBytes)
        return {{}, {{PgnProblem::TextTooLong, false, 0, 1, 1, {}}}};
    return Reader(text).run();
}

} // namespace core
