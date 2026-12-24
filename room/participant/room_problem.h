// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace room {

// Why a participant is not in the room any more. The user interface translates it.
enum class RoomProblem {
    NotConnected, // The first connection was not made or ended before joining.
    HostUnreachable, // for so long that a running game is over
    AppOutdated, // The host speaks a newer version of the protocol.
    HostOutdated,
    WrongSecret,
    TooManyAttempts, // The host needs a new room.
    RoomFull,
    InvalidName,
    SeatLost,
    OpenedElsewhere, // Another app came back to the same seat. A new participant with access() takes it over again.
    RefusedByHost, // The host did not understand this app.
    InvalidMessage, // This app did not understand the host.
    ImpossibleGame, // The host told something that contradicts the rules or the game so far.
    RoomClosed,
};

} // namespace room
