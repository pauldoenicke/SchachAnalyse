// SPDX-License-Identifier: GPL-3.0-or-later
#include "pieces/piece_import.h"

#include "board/piece_name.h"
#include "pieces/svg_check.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QSvgRenderer>
#include <QXmlStreamReader>

namespace {

// Far more than a drawing needs. The browser can only store a few megabytes.
constexpr qint64 kMaxFileSize = 300 * 1024;
constexpr int kMaxPixels = 2048;


QString pathOf(const QUrl &url)
{
    return url.isLocalFile() ? url.toLocalFile() : url.toString();
}

QHash<QString, QString> piecesWithNames()
{
    QHash<QString, QString> pieces;
    for (const auto color : {core::Color::White, core::Color::Black}) {
        for (int type = 0; type < 6; ++type) {
            const core::Piece piece{color, static_cast<core::PieceType>(type)};
            pieces.insert(pieceCode(piece), pieceName(piece));
        }
    }
    return pieces;
}

bool isWellFormed(const QByteArray &data)
{
    QXmlStreamReader reader(data);
    while (!reader.atEnd())
        reader.readNext();
    return !reader.hasError();
}

bool isDrawable(const QByteArray &data, bool svg)
{
    if (svg)
        return isHarmlessSvg(data) && QSvgRenderer(data).isValid();
    QBuffer buffer(const_cast<QByteArray *>(&data));
    QImageReader reader(&buffer, "png");
    const QSize size = reader.size();
    return size.isValid() && size.width() <= kMaxPixels && size.height() <= kMaxPixels && !reader.read().isNull();
}

} // namespace

QStringList pieceCodes()
{
    QStringList codes;
    for (const char *color : {"w", "b"}) {
        for (const char *type : {"K", "Q", "R", "B", "N", "P"})
            codes << QLatin1String(color) + QLatin1String(type);
    }
    return codes;
}

PieceImport readPieceFolder(const QUrl &folder)
{
    const QDir directory(pathOf(folder));
    QList<QUrl> files;
    for (const QFileInfo &file : directory.entryInfoList({QStringLiteral("*.svg"), QStringLiteral("*.png")}, QDir::Files))
        files << QUrl::fromLocalFile(file.filePath());
    return readPieceFiles(files);
}

PieceImport readPieceFiles(const QList<QUrl> &files)
{
    // Lower case, because names such as WK.SVG are common too.
    QHash<QString, QString> paths;
    for (const QUrl &url : files) {
        const QString path = pathOf(url);
        const QFileInfo info(path);
        const QString suffix = info.suffix().toLower();
        const QString name = info.completeBaseName().toLower();
        // If a piece exists twice, the SVG is sharper.
        if (suffix == QLatin1String("svg") || (suffix == QLatin1String("png") && !paths.contains(name)))
            paths.insert(name, path);
    }

    const QHash<QString, QString> names = piecesWithNames();
    PieceImport result;
    QStringList missing;
    QStringList damaged;
    QStringList tooLarge;
    QStringList dangerous;
    for (const QString &code : pieceCodes()) {
        const QString label = names.value(code) + QStringLiteral(" (") + code + QLatin1Char(')');
        const QString path = paths.value(code.toLower());
        if (path.isEmpty()) {
            missing << label;
            continue;
        }
        QFile file(path);
        if (file.size() > kMaxFileSize) {
            tooLarge << label;
            continue;
        }
        const bool svg = path.endsWith(QLatin1String(".svg"), Qt::CaseInsensitive);
        const QByteArray data = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        // Before anything draws it
        if (svg && isWellFormed(data) && !isHarmlessSvg(data))
            dangerous << label;
        else if (isDrawable(data, svg))
            result.images.insert(code, data);
        else
            damaged << label;
    }

    QStringList problems;
    const QString separator = QStringLiteral(", ");
    if (missing.size() == 12)
        problems << QCoreApplication::translate("PieceImport", "Keine Figuren gefunden. Nötig sind zwölf SVG- oder PNG-Dateien mit den Namen wK, wQ, wR, wB, wN, wP und bK, bQ, bR, bB, bN, bP.");
    else if (!missing.isEmpty())
        problems << QCoreApplication::translate("PieceImport", "Es fehlt: %1.").arg(missing.join(separator));
    if (!damaged.isEmpty())
        problems << QCoreApplication::translate("PieceImport", "Nicht lesbar: %1.").arg(damaged.join(separator));
    if (!dangerous.isEmpty())
        problems << QCoreApplication::translate("PieceImport", "Aus Sicherheitsgründen abgelehnt: %1. Erlaubt sind nur einfache Formen und Verläufe ohne Bilder, Effekte, Strichmuster und Verweise auf andere Dateien. Sehr aufwendige Zeichnungen gehen als PNG.").arg(dangerous.join(separator));
    if (!tooLarge.isEmpty())
        problems << QCoreApplication::translate("PieceImport", "Größer als 300 KB: %1.").arg(tooLarge.join(separator));
    if (!problems.isEmpty())
        problems << QCoreApplication::translate("PieceImport", "Die bisherigen Figuren bleiben aktiv.");
    result.problem = problems.join(QLatin1Char(' '));
    return result;
}
