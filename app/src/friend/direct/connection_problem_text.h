// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/exchange/text/text_problem.h"
#include "connections/pairing/link.h"
#include "connections/pairing/pairing_problem.h"

#include <QString>

// Why two apps did not get connected, and what the players can do
QString pairingProblemText(connections::PairingProblem problem);

// Why a text that somebody has entered is of no use, and what to do. side is the one that has entered it.
QString textProblemText(connections::TextProblem problem, connections::Side side);
