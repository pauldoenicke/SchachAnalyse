// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/notation/pgn_comparison.h"

#include "core/notation/nag.h"
#include "core/notation/pgn_tokenizer.h"

#include <optional>
#include <string>
#include <unordered_map>

namespace core {

namespace {

// How often everything occurs. The first character tells its kind.
using Inventory = std::unordered_map<std::string, int>;

void addWords(Inventory &inventory, std::string_view text)
{
    constexpr std::string_view kBlanks = " \t\r\n\v\f";
    for (std::size_t start = 0; (start = text.find_first_not_of(kBlanks, start)) != std::string_view::npos;) {
        const std::size_t end = std::min(text.find_first_of(kBlanks, start), text.size());
        ++inventory['c' + std::string(text.substr(start, end - start))];
        start = end;
    }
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
        case Kind::Header: ++inventory['h' + token.name + '\0' + token.text]; break;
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
