// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/evaluation/opening_book.h"

#include "core/evaluation/opening_list.h"
#include "core/notation/san.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>

namespace core {

namespace {

// 64-bit FNV-1a of the position without its counters. Unlike std::hash, it is good on every platform.
std::uint64_t keyOf(const Position &position)
{
    std::string text = position.fen();
    text.erase(text.rfind(' ', text.rfind(' ') - 1));
    std::uint64_t hash = 0xcbf29ce484222325;
    for (const char c : text) {
        hash ^= static_cast<unsigned char>(c);
        hash *= 0x100000001b3;
    }
    return hash;
}

// Cuts off the text before the separator, or everything if there is none.
std::string_view takeUntil(std::string_view &text, char separator)
{
    const std::string_view part = text.substr(0, text.find(separator));
    text.remove_prefix(std::min(part.size() + 1, text.size()));
    return part;
}

class Book
{
public:
    Book()
    {
        openings_.reserve(8192);
        for (std::string_view volume : kOpeningVolumes) {
            takeUntil(volume, '\n'); // names of the columns
            while (!volume.empty())
                add(takeUntil(volume, '\n'));
        }
        paths_.clear();
    }

    const Opening *find(const Position &position) const
    {
        const auto found = openings_.find(keyOf(position));
        return found == openings_.end() ? nullptr : &found->second;
    }

private:
    void add(std::string_view line)
    {
        const std::string_view eco = takeUntil(line, '\t');
        const std::string_view name = takeUntil(line, '\t');
        const std::string_view moves = line;

        Position position;
        std::uint64_t key = 0;
        while (!line.empty()) {
            const std::string_view word = takeUntil(line, ' ');
            if (word.ends_with('.')) // number of the move
                continue;
            // Most lines begin like an earlier one.
            const std::string_view path = moves.substr(0, word.data() + word.size() - moves.data());
            if (const auto known = paths_.find(path); known != paths_.end()) {
                std::tie(position, key) = known->second;
                continue;
            }
            const std::optional<Move> move = readSan(position, word).move;
            if (!move)
                return;
            position = *position.after(*move);
            key = keyOf(position);
            paths_.try_emplace(path, position, key);
            openings_.try_emplace(key);
        }
        // Several orders of moves lead to the same position, the first name counts.
        if (Opening &opening = openings_[key]; opening.name.empty())
            opening = {eco, name};
    }

    std::unordered_map<std::uint64_t, Opening> openings_; // without a name between two named positions
    std::unordered_map<std::string_view, std::pair<Position, std::uint64_t>> paths_; // only while building
};

const Book &book()
{
    static const Book instance;
    return instance;
}

} // namespace

bool isTheory(const Position &position)
{
    return book().find(position) != nullptr;
}

std::optional<Opening> findOpening(const Position &position)
{
    const Opening *opening = book().find(position);
    if (!opening || opening->name.empty())
        return std::nullopt;
    return *opening;
}

} // namespace core
