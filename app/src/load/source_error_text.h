// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sources/source_error.h"

#include <QString>

// Short name of a problem, as a heading
QString sourceErrorTitle(const SourceError &error);

// What went wrong and what can be done about it. Understandable without the heading.
QString sourceErrorText(const SourceError &error);
