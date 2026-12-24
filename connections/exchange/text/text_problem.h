// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace connections {

// Why a text that somebody has pasted is of no use. The player can simply try another one. The user interface
// translates it.
enum class TextProblem {
    NothingFound, // It contains neither an invitation nor an answer.
    Incomplete, // The end is missing.
    Damaged,
    OtherVersion, // One of the two apps is too old.
    AnswerInsteadOfInvitation, // Often one's own, pasted into the wrong app
    InvitationInsteadOfAnswer,
    Expired, // Only the host decides about that, because the clock of the guest may be wrong.
    OtherInvitation, // An answer to another invitation than the last one of this host
    OtherRoom, // An invitation of another room than the one that the guest already belongs to
    NotExpected, // The host already has an answer, or nobody is waiting for a text.
};

} // namespace connections
