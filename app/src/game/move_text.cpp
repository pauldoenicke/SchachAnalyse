// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/move_text.h"

#include "core/notation/san.h"

#include <QCoreApplication>
#include <QRegularExpression>

namespace {

QString pieceLetter(QChar letter)
{
    switch (letter.unicode()) {
    case 'K': return QCoreApplication::translate("PieceLetter", "K", "king");
    case 'Q': return QCoreApplication::translate("PieceLetter", "D", "queen");
    case 'R': return QCoreApplication::translate("PieceLetter", "T", "rook");
    case 'B': return QCoreApplication::translate("PieceLetter", "L", "bishop");
    case 'N': return QCoreApplication::translate("PieceLetter", "S", "knight");
    default: return letter;
    }
}

QString glyph(int nag)
{
    switch (nag) {
    case 1: return QStringLiteral("!");
    case 2: return QStringLiteral("?");
    case 3: return QStringLiteral("!!");
    case 4: return QStringLiteral("??");
    case 5: return QStringLiteral("!?");
    case 6: return QStringLiteral("?!");
    default: return {};
    }
}

} // namespace

QString moveText(const core::Game &game, core::Game::NodeId id)
{
    const core::Game::Node &node = game.node(id);
    if (!node.move)
        return {};
    QString text;
    for (const char letter : core::writeSan(game.node(node.parent).position, *node.move))
        text += pieceLetter(QLatin1Char(letter));
    for (const int nag : node.annotation.nags)
        text += glyph(nag);
    return text;
}

QString commentText(const std::string &comment)
{
    static const QRegularExpression command(QStringLiteral(R"(\[%[^\]]*\])"));
    return QString::fromStdString(comment).remove(command).simplified();
}
