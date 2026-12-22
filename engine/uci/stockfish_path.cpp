// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/uci/stockfish_path.h"

#include <QCoreApplication>
#include <QDir>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

QString stockfishPath()
{
#ifdef Q_OS_ANDROID
    // Android only starts programs from the folder for native libraries.
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    const QJniObject info = context.callObjectMethod(
        "getApplicationInfo", "()Landroid/content/pm/ApplicationInfo;");
    return info.getObjectField<jstring>("nativeLibraryDir").toString()
        + QStringLiteral("/libstockfish.so");
#else
    const QDir folder(QCoreApplication::applicationDirPath());
    return QDir::cleanPath(folder.filePath(QStringLiteral(STOCKFISH_PATH)));
#endif
}
