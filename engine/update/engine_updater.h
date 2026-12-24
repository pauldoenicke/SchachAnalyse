// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/update/engine_trial.h"
#include "engine/update/http_transfer.h"
#include "engine/update/release.h"
#include "engine/update/update_error.h"
#include "engine/update/update_settings.h"

#include <QBuffer>
#include <QFile>
#include <QLockFile>
#include <QObject>

#include <atomic>
#include <memory>
#include <optional>

class QThread;

// Looks for releases of Stockfish and installs them: download, checksum, unpacking and a trial run, all in a folder of
// its own. Only then the version gets its final name, so there is never an incomplete one. Does one thing at a time.
//
// The trial starts an engine. Whoever forbids engines has to call cancel() and nothing else afterwards.
//
// Nothing here waits for the disk, the network or a program for longer than a moment. Only the destructor gives a
// thread that is still unpacking a second to end.
class EngineUpdater : public QObject
{
    Q_OBJECT

public:
    enum class State { Idle, Checking, Downloading, Verifying, Testing, Removing };
    Q_ENUM(State)

    explicit EngineUpdater(const UpdateSettings &settings = {}, QObject *parent = nullptr);
    ~EngineUpdater() override;

    State state() const { return state_; }

    // All of them only work while Idle, and end with one signal after returning, unless cancelled.
    void check();
    void install(const Release &release);
    void remove(const QString &version);

    // Except for a removal, which cannot be stopped halfway. The next install() continues a download.
    void cancel();

    // Bytes that an interrupted download has left behind
    qint64 downloadedBytes(const Release &release) const;

signals:
    void stateChanged();
    void progressed(qint64 bytes);
    // The newest release, whether it is installed or not
    void checked(const Release &newest);
    void installed(const QString &version);
    void removed(const QString &version);
    // Something still uses it.
    void removalFailed(const QString &version);
    void failed(const UpdateError &error);

private:
    struct Unpacking;

    // Whatever the thread is doing right now, it stops soon and cleans up. Nobody has to wait for that.
    void abandonThread();
    void setState(State state);
    bool lockFolder();
    void removeLeftovers();
    QString downloadPath(const Release &release) const;
    void download();
    void verify();
    void test();
    void adopt();
    void fail(const UpdateError &error);
    void failLater(const UpdateError &error);
    // Ends everything that is on its way.
    void stopWork();
    void finish();

    const UpdateSettings settings_;
    const QString folder_;
    State state_ = State::Idle;
    HttpTransfer transfer_;
    QBuffer list_;

    // Only while installing
    QLockFile lock_; // against other windows of the app
    Release release_;
    QFile archive_;
    QString unpacked_; // folder of the version until it is complete
    QThread *thread_ = nullptr;
    std::shared_ptr<Unpacking> unpacking_;
    std::unique_ptr<QObject> task_; // the trial or the renaming afterwards
};
