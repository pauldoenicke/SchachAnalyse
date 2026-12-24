// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/update/engine_updater.h"

#include "engine/uci/installed_engines.h"
#include "engine/update/folder_removal.h"
#include "engine/update/patient_rename.h"
#include "engine/update/verified_archive.h"

#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QThread>
#include <QUuid>

#include <utility>

namespace {

constexpr qint64 kMaxListBytes = 8 * 1024 * 1024;
constexpr unsigned long kLongestWait = 1000; // milliseconds
const auto kProjectPath = QStringLiteral("official-stockfish/Stockfish");
const auto kDownloadStart = QStringLiteral("download-");
const auto kUnpackedStart = QStringLiteral("unpacked-");
const auto kRemovedStart = QStringLiteral("removed-");

QUrl address(const QUrl &server, const QString &path, const QString &query = {})
{
    QUrl url = server;
    url.setPath(u'/' + path);
    url.setQuery(query);
    return url;
}

QString uniqueName(const QString &start)
{
    return start + QUuid::createUuid().toString(QUuid::Id128).first(12);
}

} // namespace

// Shared with the thread. Whoever is the last to set its flag deletes the folder after a cancellation.
struct EngineUpdater::Unpacking {
    std::atomic_bool cancelled = false;
    std::atomic_bool ended = false;
    std::optional<UpdateError> error;
};

EngineUpdater::EngineUpdater(const UpdateSettings &settings, QObject *parent)
    : QObject(parent), settings_(settings), folder_(installedEnginesFolder()), transfer_(settings.timeout)
    , lock_(folder_ + QStringLiteral("/lock"))
{
    lock_.setStaleLockTime(0); // Only counts as left over if the process is gone.
    connect(&transfer_, &HttpTransfer::progressed, this, [this](qint64 bytes) {
        if (state_ == State::Downloading)
            emit progressed(bytes);
    });
    connect(&transfer_, &HttpTransfer::finished, this, [this](const std::optional<UpdateError> &error) {
        archive_.close();
        if (error && state_ == State::Checking && error->code == UpdateError::Code::TooLarge) {
            fail({UpdateError::Code::InvalidAnswer, error->details});
        } else if (error) {
            fail(*error);
        } else if (state_ == State::Downloading) {
            verify();
        } else {
            const std::optional<Release> newest = newestRelease(list_.data(), settings_.fileName + settings_.fileExtension);
            if (!newest) {
                fail({UpdateError::Code::InvalidAnswer, QStringLiteral("No list of releases")});
                return;
            }
            finish();
            emit checked(*newest);
        }
    });
    // A crash or a power failure may have left something behind.
    if (QFileInfo::exists(folder_) && lockFolder()) {
        removeLeftovers();
        lock_.unlock();
    }
}

EngineUpdater::~EngineUpdater()
{
    // Nobody may be left to hear about it.
    blockSignals(true);
    const QPointer<QThread> thread = thread_;
    cancel();
    // Usually it ends at once. If the disk does not answer, the app ends nevertheless.
    if (thread && !thread->wait(kLongestWait))
        qWarning("A Stockfish version is still being unpacked.");
}

void EngineUpdater::check()
{
    if (state_ != State::Idle)
        return;
    setState(State::Checking);
    list_.close();
    list_.setData({});
    list_.open(QIODevice::WriteOnly);
    // Previews are listed as well, but there is only one at a time.
    transfer_.get(address(settings_.api, QStringLiteral("repos/%1/releases").arg(kProjectPath), QStringLiteral("per_page=20")),
                  {settings_.api}, &list_, kMaxListBytes);
}

void EngineUpdater::install(const Release &release)
{
    if (state_ != State::Idle)
        return;
    release_ = release;
    setState(State::Downloading);
    using enum UpdateError::Code;
    if (release.size <= 0) {
        failLater({NoFile, settings_.fileName});
    } else if (release.sha256.size() != 32) {
        failLater({NoChecksum, settings_.fileName});
    } else if (release.size > settings_.maxArchiveBytes) {
        failLater({TooLarge, QStringLiteral("%1 bytes").arg(release.size)});
    } else if (!isEngineVersion(release.version)) {
        failLater({InvalidAnswer, release.version});
    } else if (!QDir().mkpath(folder_)) {
        failLater({CannotWrite, folder_});
    } else if (!lockFolder()) {
        failLater({lock_.error() == QLockFile::LockFailedError ? Busy : CannotWrite, folder_});
    } else {
        removeLeftovers();
        if (QFileInfo(installedEngineProgram(release.version)).isExecutable()) {
            // Another window was faster.
            QMetaObject::invokeMethod(this, [this] {
                finish();
                emit installed(release_.version);
            }, Qt::QueuedConnection);
            return;
        }
        // Somebody may have deleted the program, but not its folder.
        removeWithoutFollowing(folder_ + u'/' + release.version);
        download();
    }
}

void EngineUpdater::remove(const QString &version)
{
    if (state_ != State::Idle || !isEngineVersion(version))
        return;
    setState(State::Removing);
    if (!lockFolder()) {
        failLater({UpdateError::Code::Busy, folder_});
        return;
    }
    // Under another name it no longer counts, even if deleting takes longer or is interrupted.
    const QString place = folder_ + u'/' + version;
    const QString away = folder_ + u'/' + uniqueName(kRemovedStart);
    task_ = std::make_unique<QObject>();
    renamePatiently(place, away, task_.get(), [this, version, place, away](bool done) {
        if (done)
            removeWithoutFollowing(away);
        finish();
        if (done || !QFileInfo::exists(place)) // Another window was faster.
            emit removed(version);
        else
            emit removalFailed(version);
    });
}

void EngineUpdater::cancel()
{
    if (state_ == State::Idle || state_ == State::Removing)
        return;
    stopWork();
    finish();
}

qint64 EngineUpdater::downloadedBytes(const Release &release) const
{
    return qMin(QFileInfo(downloadPath(release)).size(), release.size);
}

void EngineUpdater::setState(State state)
{
    if (state == state_)
        return;
    state_ = state;
    emit stateChanged();
}

bool EngineUpdater::lockFolder()
{
    return lock_.tryLock(0);
}

void EngineUpdater::removeLeftovers()
{
    const QStringList names = QDir(folder_).entryList({kUnpackedStart + u'*', kRemovedStart + u'*'}, QDir::Dirs);
    for (const QString &name : names)
        removeWithoutFollowing(folder_ + u'/' + name);
}

// The checksum in the name keeps apart what belongs to another file.
QString EngineUpdater::downloadPath(const Release &release) const
{
    return folder_ + u'/' + kDownloadStart + QString::fromLatin1(release.sha256.toHex().left(16));
}

void EngineUpdater::download()
{
    const QString path = downloadPath(release_);
    const QStringList others = QDir(folder_).entryList({kDownloadStart + u'*'}, QDir::Files);
    for (const QString &name : others) {
        if (name != QFileInfo(path).fileName())
            QFile::remove(folder_ + u'/' + name);
    }
    qint64 present = QFileInfo(path).size();
    // Nothing is written through a link.
    if (present > release_.size || QFileInfo(path).isSymLink()) {
        QFile::remove(path);
        present = 0;
    }
    // The program is a bit larger than the archive.
    const qint64 needed = release_.size - present + 2 * release_.size;
    if (settings_.freeBytes(folder_) < needed) {
        failLater({UpdateError::Code::NoSpace, QStringLiteral("%1 bytes needed").arg(needed)});
        return;
    }
    if (present == release_.size) {
        verify();
        return;
    }
    archive_.setFileName(path);
    if (!archive_.open(QIODevice::ReadWrite | QIODevice::Unbuffered)) {
        failLater({UpdateError::Code::CannotWrite, archive_.errorString()});
        return;
    }
    const QString file = settings_.fileName + settings_.fileExtension;
    transfer_.resume(address(settings_.site, QStringLiteral("%1/releases/download/sf_%2/%3").arg(kProjectPath, release_.version, file)),
                     QList<QUrl>{settings_.site} + settings_.storage, &archive_, release_.size);
}

void EngineUpdater::verify()
{
    unpacked_ = folder_ + u'/' + uniqueName(kUnpackedStart);
    if (!QDir().mkdir(unpacked_)) {
        failLater({UpdateError::Code::CannotWrite, unpacked_});
        return;
    }
    unpacking_ = std::make_shared<Unpacking>();
    // Without a parent, because it may outlive this object.
    thread_ = QThread::create([work = unpacking_, path = downloadPath(release_), release = release_, folder = unpacked_,
                               settings = settings_] {
        work->error = unpackVerified(path, release, folder, settings, work->cancelled);
        work->ended = true;
        if (work->cancelled)
            removeWithoutFollowing(folder);
    });
    connect(thread_, &QThread::finished, thread_, &QObject::deleteLater);
    connect(thread_, &QThread::finished, this, [this, work = unpacking_] {
        if (work != unpacking_)
            return; // cancelled in the meantime
        thread_ = nullptr;
        unpacking_.reset();
        if (work->error)
            fail(*work->error);
        else
            test();
    });
    thread_->start();
    setState(State::Verifying);
}

void EngineUpdater::test()
{
    auto trial = std::make_unique<EngineTrial>(unpacked_ + u'/' + engineProgramName(), release_.version, settings_.trial, this);
    connect(trial.get(), &EngineTrial::passed, this, &EngineUpdater::adopt, Qt::QueuedConnection);
    connect(trial.get(), &EngineTrial::failed, this, [this](const QString &details) {
        fail({UpdateError::Code::TrialFailed, details});
    }, Qt::QueuedConnection);
    task_ = std::move(trial);
    setState(State::Testing);
}

void EngineUpdater::adopt()
{
    task_ = std::make_unique<QObject>(); // ends the engine
    renamePatiently(unpacked_, folder_ + u'/' + release_.version, task_.get(), [this](bool done) {
        if (!done) {
            fail({UpdateError::Code::CannotWrite, release_.version});
            return;
        }
        unpacked_.clear();
        QFile::remove(downloadPath(release_));
        finish();
        emit installed(release_.version);
    });
}

void EngineUpdater::fail(const UpdateError &error)
{
    using enum UpdateError::Code;
    // Whatever arrived is not usable, so the next attempt begins again.
    if (error.code == WrongChecksum || error.code == DamagedArchive || error.code == UnsafeArchive || error.code == TooLarge
        || error.code == TrialFailed) {
        archive_.close();
        QFile::remove(downloadPath(release_));
    }
    stopWork();
    finish();
    emit failed(error);
}

void EngineUpdater::failLater(const UpdateError &error)
{
    task_ = std::make_unique<QObject>();
    QMetaObject::invokeMethod(task_.get(), [this, error] { fail(error); }, Qt::QueuedConnection);
}

void EngineUpdater::stopWork()
{
    transfer_.cancel();
    archive_.close();
    abandonThread();
}

void EngineUpdater::abandonThread()
{
    if (!thread_)
        return;
    thread_ = nullptr;
    unpacking_->cancelled = true;
    // Otherwise the thread takes care of its folder.
    if (!std::exchange(unpacking_, nullptr)->ended)
        unpacked_.clear();
}

void EngineUpdater::finish()
{
    task_.reset();
    if (!unpacked_.isEmpty())
        removeWithoutFollowing(std::exchange(unpacked_, {}));
    lock_.unlock();
    setState(State::Idle);
}
