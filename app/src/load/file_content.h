// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QUrl>

#include <optional>

// Reads a file, but not more than one byte beyond the largest possible PGN. Nothing if that fails, or if it is
// something else, for example a folder, a pipe or a device, where reading might never end.
std::optional<QByteArray> readFile(const QUrl &url);

// The same only for the same content
QByteArray fingerprintOf(const QByteArray &content);
