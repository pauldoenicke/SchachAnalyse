// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "settings/app_theme.h"

#include <QList>

// All themes of the app. The first one is the default.
const QList<AppTheme> &themeCatalog();
