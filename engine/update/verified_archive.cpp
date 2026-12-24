// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/update/verified_archive.h"

#include "engine/uci/installed_engines.h"
#include "engine/update/archive.h"

#include <QCryptographicHash>
#include <QFile>

namespace {

constexpr qint64 kChunk = 1024 * 1024;

} // namespace

std::optional<UpdateError> unpackVerified(const QString &archive, const Release &release, const QString &folder,
                                          const UpdateSettings &settings, const std::atomic_bool &cancelled)
{
    QFile file(archive);
    if (!file.open(QIODevice::ReadOnly))
        return UpdateError{UpdateError::Code::CannotWrite, file.errorString()};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    while (!file.atEnd() && !cancelled) {
        const QByteArray data = file.read(kChunk);
        if (data.isEmpty())
            return UpdateError{UpdateError::Code::CannotWrite, file.errorString()};
        hash.addData(data);
    }
    if (release.sha256.isEmpty() || hash.result() != release.sha256)
        return UpdateError{UpdateError::Code::WrongChecksum, QString::fromLatin1(hash.result().toHex())};

    // The same open file, so nobody can exchange it in between.
    file.seek(0);
    const QString program = folder + u'/' + engineProgramName();
#ifdef Q_OS_WIN
    const QString suffix = QStringLiteral(".exe");
#else
    const QString suffix;
#endif
    const QList<WantedFile> files{
        {QStringLiteral("stockfish/") + settings.fileName + suffix, program},
        {QStringLiteral("stockfish/Copying.txt"), folder + u'/' + engineLicenseName()},
    };
    if (const std::optional<UpdateError> error =
            extractFiles(file, files, {settings.maxProgramBytes, settings.maxUnpackedBytes}, cancelled))
        return error;
    using enum QFileDevice::Permission;
    if (!QFile::setPermissions(program, ReadOwner | WriteOwner | ExeOwner | ReadGroup | ExeGroup | ReadOther | ExeOther))
        return UpdateError{UpdateError::Code::CannotWrite, program};
    return std::nullopt;
}
