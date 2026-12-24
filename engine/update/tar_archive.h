// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/update/archive.h"

std::optional<UpdateError> extractFromTarGz(QIODevice &archive, const QList<WantedFile> &files, const ArchiveLimits &limits,
                                            const std::atomic_bool &cancelled);
