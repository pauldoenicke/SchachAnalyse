// SPDX-License-Identifier: GPL-3.0-or-later
#include "pieces/piece_sets.h"

#include "pieces/piece_import.h"

#include <QFile>
#include <QSettings>
#include <QStandardPaths>

#include <memory>

namespace {

std::unique_ptr<QSettings> storage()
{
#ifdef Q_OS_WASM
    // Files do not survive a reload in the browser, but the settings do.
    auto settings = std::make_unique<QSettings>();
#else
    auto settings = std::make_unique<QSettings>(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/pieces.ini"),
        QSettings::IniFormat);
#endif
    settings->beginGroup("pieces");
    return settings;
}

} // namespace

PieceSets::PieceSets(QObject *parent) : QObject(parent)
{
    const auto settings = storage();
    for (const QString &code : pieceCodes()) {
        const QByteArray data = QByteArray::fromBase64(settings->value(code).toByteArray());
        if (data.isEmpty()) {
            imported_.clear();
            return;
        }
        imported_.insert(code, data);
    }
}

QByteArray PieceSets::image(const QString &set, const QString &piece) const
{
    if (set == QLatin1String("imported") && imported_.contains(piece))
        return imported_.value(piece);
    const QString folder = set == QLatin1String("angular") ? set : QStringLiteral("soft");
    QFile file(QStringLiteral(":/pieces/") + folder + QLatin1Char('/') + piece + QStringLiteral(".svg"));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QString PieceSets::importFolder(const QUrl &folder)
{
    return use(readPieceFolder(folder));
}

QString PieceSets::importFiles(const QList<QUrl> &files)
{
    return use(readPieceFiles(files));
}

QString PieceSets::use(const PieceImport &import)
{
    if (!import.problem.isEmpty())
        return import.problem;
    const auto settings = storage();
    for (const auto &[code, data] : import.images.asKeyValueRange())
        settings->setValue(code, data.toBase64());
    settings->sync();
    imported_ = import.images;
    ++revision_;
    emit importedChanged();
    if (settings->status() != QSettings::NoError)
        return tr("Die Figuren sind aktiv, ließen sich aber nicht speichern. Nach einem Neustart fehlen sie.");
    return {};
}
