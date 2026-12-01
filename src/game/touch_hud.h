// Android phone port: the pictures of play's on-screen controls (util/touch_ui.h has their places): the reload button
// and The Typing of the Dead 0's keyboard. Draw-only.
#pragma once

#include "util/touch_ui.h"

namespace hotd::game {

// the pistol button; pressed: lit for a moment after a touch
void drawReloadButton(const hotd::touch::Button& b, bool pressed, int ww, int wh);
// the pause button: faint, the game seen through it
void drawPauseButton(const hotd::touch::Button& b, int ww, int wh);
// the keyboard, see-through so the game shows behind it; pressed: the key lit (-1 none)
void drawTouchKeyboard(const hotd::touch::Keyboard& kb, int pressed, int ww, int wh);

} // namespace hotd::game
