// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/connection/connection.h"

#include <functional>
#include <memory>

namespace connections {

// For the player whose app is the host: connections within the process, without network. Every call of the result makes
// a new one, whose other end goes to the host as soon as it is open. The host has to be alive whenever the event loop
// runs.
room::Dial dialWithinApp(std::function<void(std::unique_ptr<room::Connection>)> host);

} // namespace connections
