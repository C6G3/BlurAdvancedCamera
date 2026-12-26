#pragma once
// What the plugin draws on the round map of the race's display while the player isn't in his car, there where it is: a small tile, like that of
// the showroom in the game's menu. Painter.cpp brings it to the screen.

#include "Canvas.hpp"

namespace camera {

/// `scale` is how many pixels a pixel of a screen with 1080 lines gets. The place that is meant is in the middle of the drawing.
Drawing drawCarMark(float scale);

} // namespace camera
