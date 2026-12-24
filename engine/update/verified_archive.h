// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/update/release.h"
#include "engine/update/update_error.h"
#include "engine/update/update_settings.h"

#include <atomic>
#include <optional>

// Compares the archive with the checksum of the release and only then unpacks program and license text to the folder,
// which must exist and be empty. Takes a moment, so it belongs into a thread of its own.
std::optional<UpdateError> unpackVerified(const QString &archive, const Release &release, const QString &folder,
                                          const UpdateSettings &settings, const std::atomic_bool &cancelled);
