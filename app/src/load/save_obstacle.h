// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sources/loaded_game.h"

#include <QByteArray>
#include <QString>

// Why the file must not be replaced by the one game that is shown from it: something in it would be lost. Empty if
// it is certain that nothing would. In doubt there is always a reason.
QString saveObstacle(const QString &fileName, const QByteArray &content, const LoadResult &loaded);
