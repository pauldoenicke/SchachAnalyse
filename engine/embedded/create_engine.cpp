// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/create_engine.h"

#include "engine/embedded/embedded_engine.h"

#include <QCoreApplication>
#include <QDir>

QList<EngineVariant> engineVariants()
{
    return {{QStringLiteral("bundled")}};
}

std::unique_ptr<Engine> createEngine(const QString &)
{
    const QDir folder(QCoreApplication::applicationDirPath());
    return std::make_unique<EmbeddedEngine>(folder.filePath(QStringLiteral(STOCKFISH_NET)));
}
