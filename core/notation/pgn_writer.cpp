// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/notation/pgn_writer.h"

#include "core/notation/clock.h"
#include "core/notation/san.h"

#include <algorithm>

namespace core {

namespace {

// The PGN standard puts these headers in this order before all others.
constexpr std::string_view kFirstHeaders[] = {"Event", "Site", "Date", "Round", "White", "Black"};
// Stored elsewhere in Game.
constexpr std::string_view kOwnHeaders[] = {"Result", "SetUp", "FEN"};

template<typename List>
bool contains(const List &list, std::string_view name)
{
    return std::find(std::begin(list), std::end(list), name) != std::end(list);
}

class Writer
{
public:
    explicit Writer(const Game &game) : game_(game) { }

    std::string write()
    {
        writeHeaders();
        writeComment(game_.node(Game::kStart).annotation);
        writeMoves();
        addWord(toText(game_.result()));
        return std::move(text_) + "\n\n";
    }

private:
    void writeHeaders()
    {
        for (const std::string_view name : kFirstHeaders) {
            for (const Game::Header &header : game_.headers()) {
                if (header.name == name)
                    writeHeader(name, header.value);
            }
        }
        writeHeader("Result", toText(game_.result()));
        const std::string start = game_.node(Game::kStart).position.fen();
        if (start != Position().fen()) {
            writeHeader("SetUp", "1");
            writeHeader("FEN", start);
        }
        for (const Game::Header &header : game_.headers()) {
            if (!contains(kFirstHeaders, header.name) && !contains(kOwnHeaders, header.name))
                writeHeader(header.name, header.value);
        }
        text_ += '\n';
    }

    void writeHeader(std::string_view name, std::string_view value)
    {
        text_.append("[").append(name).append(" \"");
        for (const char c : value) {
            if (c == '"' || c == '\\')
                text_ += '\\';
            text_ += c == '\n' ? ' ' : c;
        }
        text_ += "\"]\n";
    }

    void writeMoves()
    {
        const std::vector<Game::NodeId> &played = game_.mainLine();
        for (std::size_t i = 1; i < played.size(); ++i) {
            writeAnnotatedMove(played[i]);
            const std::vector<Game::NodeId> &children = game_.node(played[i - 1]).children;
            for (std::size_t other = 1; other < children.size(); ++other) {
                openVariation();
                writeAnnotatedMove(children[other]);
                writeRest(children[other]);
                closeVariation();
            }
        }

        const Game::NodeId last = played.back();
        if (game_.node(last).children.empty())
            return;
        openVariation();
        if (last != Game::kStart)
            writeMove(last);
        writeRest(last);
        closeVariation();
    }

    // Writes everything that follows id, which is not a played move or the last one. Without recursion,
    // because variations can nest as deeply as there are moves.
    void writeRest(Game::NodeId id)
    {
        struct Line
        {
            Game::NodeId id;
            std::size_t nextChild = 0;
        };
        std::vector<Line> lines{{id}};
        while (true) {
            Line &line = lines.back();
            const std::vector<Game::NodeId> &children = game_.node(line.id).children;
            if (children.empty()) {
                lines.pop_back();
                if (lines.empty())
                    return;
                closeVariation();
            } else if (line.nextChild == 0) {
                writeAnnotatedMove(children[line.nextChild++]);
            } else if (line.nextChild < children.size()) {
                const Game::NodeId alternative = children[line.nextChild++];
                openVariation();
                writeAnnotatedMove(alternative);
                lines.push_back({alternative});
            } else {
                line = {children.front()};
            }
        }
    }

    void writeAnnotatedMove(Game::NodeId id)
    {
        const Game::Annotation &annotation = game_.node(id).annotation;
        if (!annotation.commentBefore.empty())
            writeBraces(annotation.commentBefore);
        writeMove(id);
        for (const int nag : annotation.nags)
            addWord('$' + std::to_string(nag));
        writeComment(annotation);
    }

    void writeMove(Game::NodeId id)
    {
        const Game::Node &node = game_.node(id);
        const Position &before = game_.node(node.parent).position;
        const bool white = before.sideToMove() == Color::White;
        if (white || numberNeeded_)
            addWord(std::to_string(before.fullmoveNumber()) + (white ? "." : "..."));
        numberNeeded_ = false;
        addWord(writeSan(before, *node.move));
    }

    void writeComment(const Game::Annotation &annotation)
    {
        std::string comment = annotation.clock ? writeClock(*annotation.clock) : std::string();
        if (!comment.empty() && !annotation.comment.empty())
            comment += ' ';
        comment += annotation.comment;
        if (!comment.empty())
            writeBraces(std::move(comment));
    }

    void writeBraces(std::string comment)
    {
        // PGN has no way to escape a closing brace.
        std::replace(comment.begin(), comment.end(), '}', ')');
        // PgnTokenizer takes a line like this for the start of the next game.
        for (std::size_t at = 0; (at = comment.find("\n[Event \"", at)) != std::string::npos;)
            comment[at] = ' ';
        addWord('{' + comment + '}');
        numberNeeded_ = true;
    }

    void openVariation()
    {
        addWord("(");
        numberNeeded_ = true;
    }

    void closeVariation()
    {
        text_ += ')';
        numberNeeded_ = true;
    }

    void addWord(std::string_view word)
    {
        if (text_.back() != '\n' && text_.back() != '(')
            text_ += ' ';
        text_ += word;
    }

    const Game &game_;
    std::string text_;
    bool numberNeeded_ = true;
};

} // namespace

std::string writePgn(const Game &game)
{
    return Writer(game).write();
}

std::string writePgn(const std::vector<Game> &games)
{
    std::string text;
    for (const Game &game : games)
        text += writePgn(game);
    return text;
}

} // namespace core
