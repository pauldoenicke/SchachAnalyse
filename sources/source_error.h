// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/notation/pgn_reader.h"

#include <QString>

#include <vector>

struct SourceError {
    enum class Code {
        // Input
        EmptyInput,
        UnknownInput, // neither a username nor a link, PGN or FEN
        UnsupportedLink, // a link, but not to a game or player on Chess.com
        InvalidUsername,
        InvalidPgn, // pgnIssues gives the reasons.
        InvalidFen, // fenError gives the reason.
        // Chess.com
        PlayerNotFound,
        AccountClosed,
        GameNotFound,
        GameNotAmongRecent, // Only the newest months of the player were searched.
        GameNotArchivedYet, // It has only just ended, Chess.com adds it to the archive later.
        GameNotFinished,
        UnsupportedVariant,
        // Network
        NoConnection,
        TimedOut,
        RateLimited, // retryAfterSeconds
        ServerFailure,
        InvalidResponse,
        ResponseTooLarge,
        RedirectRefused, // The server pointed to a foreign host.
        InsecureConnection, // The certificate could not be verified.
        TlsUnavailable, // The system lacks a library for encrypted connections.
    };
    Code code = Code::UnknownInput;
    QString details = {}; // for logs, the user interface translates the code
    int retryAfterSeconds = 0;
    core::FenError fenError = core::FenError::None;
    std::vector<core::PgnIssue> pgnIssues = {};
};
