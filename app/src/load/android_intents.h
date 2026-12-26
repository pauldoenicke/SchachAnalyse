// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class GameLoader;

// Lets the activity of the app hand over what other apps send, also what has started the app. Only on Android. The
// window has to be there already.
void receiveAndroidIntents(GameLoader *loader);
