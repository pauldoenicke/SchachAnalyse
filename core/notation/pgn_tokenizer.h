// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <string_view>

namespace core {

struct PgnToken
{
    enum class Kind {
        End,
        Header, // name and text
        MalformedHeader, // name, as far as readable. text is the skipped part.
        Comment,
        UnclosedComment,
        VariationStart,
        VariationEnd,
        Nag, // text holds the digits.
        Result,
        Word, // usually a move
    };

    Kind kind = Kind::End;
    std::string name;
    std::string text;
    bool afterMoveNumber = false;
    int line = 1;
    int column = 1;
};

// Splits PGN into tokens and skips move numbers. Reads every position only once, so that even
// deliberately broken files take no more than linear time.
class PgnTokenizer
{
public:
    // text must outlive the tokenizer.
    explicit PgnTokenizer(std::string_view text);

    PgnToken next();

    // Whether anything so far is in no token: lines that begin with %, or a character that a comment cannot contain
    bool hasSkippedText() const { return hasSkippedText_; }

private:
    bool atEnd() const { return position_ >= text_.size(); }
    char current() const { return text_[position_]; }
    bool atLineEnd() const { return atEnd() || current() == '\n'; }
    void advance();
    void skipLine();
    PgnToken tokenHere() const;

    void readBracket(PgnToken &token);
    bool readHeader(PgnToken &token);
    void readComment(PgnToken &token);
    void readLineComment(PgnToken &token);
    bool readWord(PgnToken &token);
    std::size_t wordEnd() const;

    std::string_view text_;
    std::size_t position_ = 0;
    std::size_t lineStart_ = 0;
    std::size_t noHeaderEndBefore_ = 0; // saves searching the same line again and again
    int line_ = 1;
    bool hasSkippedText_ = false;
};

} // namespace core
