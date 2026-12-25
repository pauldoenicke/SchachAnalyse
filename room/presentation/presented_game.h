// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"

#include <QString>

#include <optional>

namespace room {

// The PGN of a presented game is never longer. That is far more than any real game needs.
inline constexpr qsizetype kLongestPresentedGame = 256 * 1024;
inline constexpr qsizetype kLongestGameInfo = 100; // characters of one field in PresentationInfo

// What the guest of a presentation sees before joining
struct PresentationInfo
{
    QString white;
    QString black;
    QString result; // as in PGN, for example 1-0
    QString date; // as in PGN, may be empty

    bool operator==(const PresentationInfo &) const = default;
};

// Only what a presentation needs: the headers, the played moves and the result. Variations, comments and clock times
// stay at home. Empty if the game is not finished or too long.
std::optional<QString> writePresentedGame(const core::Game &game);
// From a stranger: exactly one finished game without any problem, and nothing else.
std::optional<core::Game> readPresentedGame(const QString &pgn);

PresentationInfo presentationInfo(const core::Game &game);
// Short plain texts without invisible characters
bool isValid(const PresentationInfo &info);

} // namespace room
