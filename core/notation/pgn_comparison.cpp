// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/notation/pgn_comparison.h"

#include "core/notation/clock.h"
#include "core/notation/fen.h"
#include "core/notation/nag.h"
#include "core/notation/pgn_tokenizer.h"

#include <optional>
#include <string>
#include <unordered_map>

namespace core {

namespace {

// How often everything occurs. The first character tells its kind.
using Inventory = std::unordered_map<std::string, int>;

// There are many ways to write the same time, such as 01:30:00 and 1:30:00.
std::string sameForSameTime(std::string_view word)
{
    std::string command = "[%clk " + std::string(word) + ']';
    const auto time = takeClock(command);
    return time ? writeClock(*time) : std::string(word);
}

void addWords(Inventory &inventory, std::string_view text)
{
    constexpr std::string_view kBlanks = " \t\r\n\v\f";
    constexpr std::string_view kEnds = " \t\r\n\v\f[]"; // Commands may follow each other without a blank.
    bool isTime = false;
    for (std::size_t start = 0; (start = text.find_first_not_of(kBlanks, start)) != std::string_view::npos;) {
        const std::size_t end = std::max(start + 1, std::min(text.find_first_of(kEnds, start), text.size()));
        const std::string_view word = text.substr(start, end - start);
        ++inventory['c' + (isTime ? sameForSameTime(word) : std::string(word))];
        isTime = word == "%clk";
        start = end;
    }
}

void addHeader(Inventory &inventory, const PgnToken &header)
{
    std::string text = header.text;
    if (header.name == "FEN") {
        // The writer leaves out the usual start and en passant squares without a pawn that could capture.
        if (const FenResult read = readFen(text); read.position)
            text = read.position->fen();
        if (text == Position().fen())
            return;
    } else if (header.name == "SetUp" && text == "1") {
        return; // Only announces the FEN.
    }
    ++inventory['h' + header.name + '\0' + text];
}

void addWord(Inventory &inventory, std::string_view word)
{
    if (word == "e.p." || word == "ep")
        return;
    if (word == "N") {
        ++inventory['n' + std::to_string(kNovelty)];
        return;
    }
    const std::size_t end = word.find_last_not_of("!?") + 1;
    if (const auto nag = nagFromSymbol(word.substr(end)))
        ++inventory['n' + std::to_string(*nag)];
    // There are many ways to write the same move, and the reader has understood all of them.
    if (end > 0)
        ++inventory["m"];
}

// Nothing if there is something that no token contains.
std::optional<Inventory> inventoryOf(std::string_view text)
{
    Inventory inventory;
    PgnTokenizer tokenizer(text);
    while (true) {
        const PgnToken token = tokenizer.next();
        using Kind = PgnToken::Kind;
        switch (token.kind) {
        case Kind::End:
            if (tokenizer.hasSkippedText())
                return std::nullopt;
            return inventory;
        case Kind::Header: addHeader(inventory, token); break;
        case Kind::Comment: addWords(inventory, token.text); break;
        case Kind::Nag: ++inventory['n' + token.text]; break;
        case Kind::Word: addWord(inventory, token.text); break;
        case Kind::MalformedHeader:
        case Kind::UnclosedComment: return std::nullopt;
        case Kind::VariationStart:
        case Kind::VariationEnd:
        case Kind::Result: break;
        }
    }
}

} // namespace

bool keepsEverything(std::string_view original, std::string_view written)
{
    const std::optional<Inventory> before = inventoryOf(original);
    const std::optional<Inventory> after = inventoryOf(written);
    if (!before || !after)
        return false;
    for (const auto &[thing, count] : *before) {
        const auto kept = after->find(thing);
        if (kept == after->end() || kept->second < count)
            return false;
    }
    return true;
}

} // namespace core
