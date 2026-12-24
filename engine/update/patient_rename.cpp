// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/update/patient_rename.h"

#include <QDir>
#include <QFileInfo>
#include <QTimer>

#include <chrono>
#include <utility>

using namespace std::chrono_literals;

namespace {

constexpr int kAttempts = 50;
constexpr auto kPause = 100ms;

void attempt(const QString &from, const QString &to, QObject *context, std::function<void(bool)> callback, int left)
{
    const bool done = QDir().rename(from, to);
    if (done || left == 0 || !QFileInfo::exists(from)) {
        callback(done);
        return;
    }
    QTimer::singleShot(kPause, context, [=, callback = std::move(callback)] { attempt(from, to, context, callback, left - 1); });
}

} // namespace

void renamePatiently(const QString &from, const QString &to, QObject *context, std::function<void(bool done)> callback)
{
    QTimer::singleShot(0, context, [=, callback = std::move(callback)] { attempt(from, to, context, callback, kAttempts); });
}
