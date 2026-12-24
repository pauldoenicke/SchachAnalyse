// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/notation/pgn_tokenizer.h"

#include <algorithm>

namespace core {

namespace {

constexpr std::string_view kDelimiters = " \t\r\n\v\f{}()[];$*";
constexpr std::string_view kDigits = "0123456789";
constexpr std::string_view kEllipsis = "…";

bool isBlank(char c)
{
    return c == ' ' || (c >= '\t' && c <= '\r');
}

bool isNameCharacter(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

std::string trimmed(std::string_view text)
{
    while (!text.empty() && isBlank(text.front()))
        text.remove_prefix(1);
    while (!text.empty() && isBlank(text.back()))
        text.remove_suffix(1);
    return std::string(text);
}

bool isResult(std::string_view word)
{
    return word == "1-0" || word == "0-1" || word == "1/2-1/2" || word == "1/2" || word == "½-½";
}

// "12.e4" without a space and "12…" occur as well, whereas 0-0 is a move.
std::string_view withoutMoveNumber(std::string_view word)
{
    if (word.starts_with("0-0"))
        return word;
    word.remove_prefix(std::min(word.find_first_not_of(kDigits), word.size()));
    while (word.starts_with('.') || word.starts_with(kEllipsis))
        word.remove_prefix(word.starts_with('.') ? 1 : kEllipsis.size());
    return word;
}

} // namespace

PgnTokenizer::PgnTokenizer(std::string_view text) : text_(text)
{
    if (text_.starts_with("\xEF\xBB\xBF"))
        text_.remove_prefix(3);
}

void PgnTokenizer::advance()
{
    if (text_[position_++] == '\n') {
        ++line_;
        lineStart_ = position_;
    }
}

void PgnTokenizer::skipLine()
{
    while (!atLineEnd())
        advance();
}

PgnToken PgnTokenizer::next()
{
    bool afterMoveNumber = false;
    while (!atEnd()) {
        const char c = current();
        if (isBlank(c)) {
            advance();
            continue;
        }
        if (c == '%' && position_ == lineStart_) {
            hasSkippedText_ = true;
            skipLine();
            continue;
        }

        PgnToken token = tokenHere();
        const auto single = [&](PgnToken::Kind kind) {
            token.kind = kind;
            token.text = c;
            advance();
            return token;
        };
        switch (c) {
        case '[':
            readBracket(token);
            return token;
        case '{':
            readComment(token);
            return token;
        case ';':
            readLineComment(token);
            return token;
        case '(':
            return single(PgnToken::Kind::VariationStart);
        case ')':
            return single(PgnToken::Kind::VariationEnd);
        case '*':
            return single(PgnToken::Kind::Result);
        case '}':
        case ']':
            return single(PgnToken::Kind::Word);
        case '$':
            advance();
            token.kind = PgnToken::Kind::Nag;
            while (!atEnd() && kDigits.find(current()) != std::string_view::npos) {
                token.text += current();
                advance();
            }
            return token;
        default:
            if (readWord(token)) {
                token.afterMoveNumber |= afterMoveNumber;
                return token;
            }
            afterMoveNumber = true;
        }
    }
    return tokenHere();
}

PgnToken PgnTokenizer::tokenHere() const
{
    PgnToken token;
    token.line = line_;
    token.column = static_cast<int>(position_ - lineStart_) + 1;
    return token;
}

void PgnTokenizer::readBracket(PgnToken &token)
{
    const std::size_t start = position_;
    // Commands such as [%clk 0:01:00] belong in comments, but some files lack the braces.
    const bool command = text_.substr(start).starts_with("[%");
    if (!command && readHeader(token))
        return;

    // Only skip the brackets, there may be moves behind them. No line break has been passed yet.
    position_ = start;
    while (!atLineEnd() && current() != ']')
        advance();
    const bool closed = !atLineEnd();
    if (closed)
        advance();
    token.kind = command && closed ? PgnToken::Kind::Comment : PgnToken::Kind::MalformedHeader;
    token.text = text_.substr(start, position_ - start);
}

bool PgnTokenizer::readHeader(PgnToken &token)
{
    const auto skipBlanks = [&] {
        while (!atLineEnd() && isBlank(current()))
            advance();
    };

    advance();
    skipBlanks();
    while (!atLineEnd() && isNameCharacter(current())) {
        token.name += current();
        advance();
    }
    skipBlanks();
    if (token.name.empty() || atLineEnd() || current() != '"' || position_ < noHeaderEndBefore_)
        return false;
    advance();

    while (!atLineEnd()) {
        const char c = current();
        advance();
        if (c == '\\' && !atLineEnd() && (current() == '"' || current() == '\\')) {
            token.text += current();
            advance();
        } else if (c == '"') {
            // Some files do not escape quotes inside the value. Only the last one precedes the bracket.
            const std::size_t afterQuote = position_;
            skipBlanks();
            if (!atLineEnd() && current() == ']') {
                advance();
                token.kind = PgnToken::Kind::Header;
                return true;
            }
            token.text += c;
            token.text.append(text_.substr(afterQuote, position_ - afterQuote));
        } else {
            token.text += c;
        }
    }
    noHeaderEndBefore_ = position_;
    return false;
}

void PgnTokenizer::readComment(PgnToken &token)
{
    advance();
    const std::size_t start = position_;
    while (!atEnd() && current() != '}') {
        // If the closing brace is missing, the comment should not swallow the next game.
        if (position_ == lineStart_ && text_.substr(position_).starts_with("[Event \""))
            break;
        advance();
    }
    if (atEnd() || current() != '}') {
        token.kind = PgnToken::Kind::UnclosedComment;
        return;
    }
    token.kind = PgnToken::Kind::Comment;
    token.text = trimmed(text_.substr(start, position_ - start));
    advance();
}

void PgnTokenizer::readLineComment(PgnToken &token)
{
    advance();
    const std::size_t start = position_;
    skipLine();
    token.kind = PgnToken::Kind::Comment;
    token.text = trimmed(text_.substr(start, position_ - start));
    // Comments are always written in braces, where this character would end the text.
    hasSkippedText_ = hasSkippedText_ || token.text.find('}') != std::string::npos;
    std::replace(token.text.begin(), token.text.end(), '}', ')');
}

bool PgnTokenizer::readWord(PgnToken &token)
{
    const std::size_t end = wordEnd();
    const std::string_view word = text_.substr(position_, end - position_);
    position_ = end;
    if (isResult(word)) {
        token.kind = PgnToken::Kind::Result;
        token.text = word;
        return true;
    }
    token.kind = PgnToken::Kind::Word;
    token.text = withoutMoveNumber(word);
    token.afterMoveNumber = token.text.size() < word.size();
    return !token.text.empty();
}

// The end of the word at the current position. In "Qh4#0-1" the result is a word of its own.
std::size_t PgnTokenizer::wordEnd() const
{
    const std::size_t end = std::min(text_.find_first_of(kDelimiters, position_), text_.size());
    const std::string_view word = text_.substr(position_, end - position_);
    for (const std::string_view result : {"1/2-1/2", "1-0", "0-1"}) {
        if (!word.ends_with(result))
            continue;
        const std::string_view move = withoutMoveNumber(word.substr(0, word.size() - result.size()));
        const bool isMove = !move.empty() && (move.starts_with("0-0") || kDigits.find(move.front()) == std::string_view::npos);
        return isMove ? end - result.size() : end;
    }
    return end;
}

} // namespace core
