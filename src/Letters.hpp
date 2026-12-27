#pragma once
// Text for the drawings of the plugin.

#include "Canvas.hpp"

#include <windows.h>

#include <string>
#include <vector>

namespace camera {

/// Letters, as how much of each pixel they cover.
class Letters {
public:
    /// `weight`: FW_BOLD and so on. `height` in pixels.
    Letters(const std::string& utf8, const wchar_t* face, int weight, float height);

    float width() const { return static_cast<float>(m_width); }
    float height() const { return static_cast<float>(m_height); }

    /// With its middle at this height.
    void draw(Canvas& canvas, float left, float middle, const Colour& colour) const;
    /// How much of a pixel is covered. From the upper left corner of it all.
    float cover(float x, float y) const;

private:
    int m_width = 0, m_height = 0;
    std::vector<float> m_cover;
};

/// The name of a player, for over his head: white, with a dark edge, so that it can be read in front of everything.
/// `scale` is how many pixels a pixel of a screen with 1080 lines gets.
Drawing drawName(const std::string& utf8, float scale);

} // namespace camera
