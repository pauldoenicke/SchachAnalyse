// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/fairplay/game_digest.h"

#include "core/notation/uci.h"
#include "room/protocol/message.h"

#include <QCryptographicHash>

namespace room {

QByteArray gameDigest(const QByteArray &nonce, const core::Game &game, int moves)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(nonce);
    hash.addData(' ' + QByteArray::number(kProtocolVersion) + ' ');
    hash.addData(QByteArray::fromStdString(game.node(core::Game::kStart).position.fen()));
    for (int number = 1; number <= moves; ++number) {
        const core::Game::NodeId id = game.mainLine()[static_cast<std::size_t>(number)];
        hash.addData(' ' + QByteArray::fromStdString(core::writeUci(*game.node(id).move)));
    }
    return hash.result().toHex();
}

} // namespace room
