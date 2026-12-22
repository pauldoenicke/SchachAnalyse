// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/player.h"

#include "board/piece_name.h"

#include <QCoreApplication>

#include <algorithm>
#include <array>

namespace {

constexpr std::array kPieceTypes = {core::PieceType::Pawn, core::PieceType::Knight, core::PieceType::Bishop,
                                    core::PieceType::Rook, core::PieceType::Queen};

int value(core::PieceType type)
{
    switch (type) {
    case core::PieceType::Pawn: return 1;
    case core::PieceType::Knight:
    case core::PieceType::Bishop: return 3;
    case core::PieceType::Rook: return 5;
    case core::PieceType::Queen: return 9;
    case core::PieceType::King: break;
    }
    return 0;
}

int lead(const core::Position &position, core::Color color)
{
    int sum = 0;
    for (std::uint8_t index = 0; index < 64; ++index) {
        if (const auto piece = position.pieceAt({index}))
            sum += piece->color == color ? value(piece->type) : -value(piece->type);
    }
    return std::max(sum, 0);
}

std::optional<core::PieceType> capturedBy(const core::Position &before, const core::Move &move)
{
    if (const auto piece = before.pieceAt(move.to))
        return piece->type;
    // A pawn only changes its file when capturing, so an empty target square means en passant.
    if (before.pieceAt(move.from)->type == core::PieceType::Pawn && move.from.file() != move.to.file())
        return core::PieceType::Pawn;
    return std::nullopt;
}

// For example 1:05:09, 8:59 or 0:07
QString clockText(std::chrono::milliseconds time)
{
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(time).count();
    const QChar zero(u'0');
    const QString end = QStringLiteral(":%1").arg(seconds % 60, 2, 10, zero);
    const auto minutes = seconds / 60;
    return minutes < 60 ? QString::number(minutes) + end
                        : QStringLiteral("%1:%2").arg(minutes / 60).arg(minutes % 60, 2, 10, zero) + end;
}

QString headerText(const core::Game &game, std::string_view name)
{
    const std::string_view text = game.header(name);
    return text == "?" || text == "-" || text == "0" ? QString() : QString::fromUtf8(text.data(), text.size());
}

} // namespace

Player playerAt(const core::Game &game, core::Game::NodeId id, core::Color color)
{
    const bool white = color == core::Color::White;
    const core::Color opponent = white ? core::Color::Black : core::Color::White;

    Player player;
    player.name = headerText(game, white ? "White" : "Black");
    if (player.name.isEmpty())
        player.name = white ? QCoreApplication::translate("Player", "Weiß") : QCoreApplication::translate("Player", "Schwarz");
    player.rating = headerText(game, white ? "WhiteElo" : "BlackElo");
    player.advantage = lead(game.node(id).position, color);

    std::array<int, kPieceTypes.size()> captured{};
    for (auto current = id; current != core::Game::kStart; current = game.node(current).parent) {
        const core::Game::Node &node = game.node(current);
        const core::Position &before = game.node(node.parent).position;
        if (before.sideToMove() != color)
            continue;
        if (player.clock.isEmpty() && node.annotation.clock)
            player.clock = clockText(*node.annotation.clock);
        if (const auto type = capturedBy(before, *node.move))
            ++captured[std::ranges::find(kPieceTypes, *type) - kPieceTypes.begin()];
    }

    QStringList names;
    for (std::size_t i = 0; i < kPieceTypes.size(); ++i) {
        for (int n = 0; n < captured[i]; ++n) {
            player.captured << pieceCode({opponent, kPieceTypes[i]});
            names << pieceName({opponent, kPieceTypes[i]});
        }
    }
    player.capturedText = names.join(QStringLiteral(", "));
    return player;
}
