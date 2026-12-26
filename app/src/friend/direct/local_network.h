// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Since Android 17, an app may only reach devices in the same network if the user allows it. Asks for that, unless it
// is already decided. A connection that is being made goes on by itself as soon as the user has agreed. iOS asks on its
// own, all other systems do not ask.
void askForLocalNetwork();
