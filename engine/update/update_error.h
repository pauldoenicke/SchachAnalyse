// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QString>

// Why looking for a version or installing it has failed. The user interface translates the code.
struct UpdateError {
    enum class Code {
        NoConnection,
        ConnectionLost, // in the middle of a download, which can be continued
        InsecureConnection,
        RedirectRefused, // to a server that does not belong to GitHub
        RateLimited,
        ServerFailure,
        InvalidAnswer,
        NoFile, // for this system
        NoChecksum,
        WrongChecksum,
        TooLarge,
        DamagedArchive,
        UnsafeArchive, // contains links or paths that lead outside
        NoSpace,
        CannotWrite,
        TrialFailed,
        Busy, // Another window of the app is installing or removing a version.
    };
    Code code;
    QString details = {}; // for logs
    QDateTime retryAt = {}; // only for RateLimited, invalid if unknown
};
