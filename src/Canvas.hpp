#pragma once
// Draws into memory, pixel by pixel: the panel with the keys, and the mark on the map. Painter.cpp brings the result to the screen.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace camera {

struct Colour {
    float red = 0, green = 0, blue = 0;
};

inline Colour mixed(const Colour& a, const Colour& b, float share)
{
    return {a.red + (b.red - a.red) * share, a.green + (b.green - a.green) * share, a.blue + (b.blue - a.blue) * share};
}

/// 0 below `from`, 1 above `to`, and soft in between.
inline float soft(float from, float to, float value)
{
    const float share = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
    return share * share * (3 - 2 * share);
}

struct Box {
    float left, top, right, bottom;

    Box larger(float by) const { return {left - by, top - by, right + by, bottom + by}; }
};

/// How far a point is from the edge of a box with round corners: less than 0 inside.
inline float distance(const Box& box, float radius, float x, float y)
{
    const float halfWidth = (box.right - box.left) / 2, halfHeight = (box.bottom - box.top) / 2;
    const float round = std::min({radius, halfWidth, halfHeight});
    const float outsideX = std::abs(x - (box.left + box.right) / 2) - halfWidth + round;
    const float outsideY = std::abs(y - (box.top + box.bottom) / 2) - halfHeight + round;
    return std::hypot(std::max(outsideX, 0.0f), std::max(outsideY, 0.0f)) + std::min(std::max(outsideX, outsideY), 0.0f) - round;
}

/// The colours are already multiplied with how solid they are.
struct Drawing {
    int width = 0, height = 0;
    std::vector<std::uint32_t> pixels; ///< alpha, red, green, blue, eight bits each
};

class Canvas {
public:
    Canvas(float width, float height) : m_width(static_cast<int>(std::ceil(width))), m_height(static_cast<int>(std::ceil(height))), m_pixels(m_width * m_height) {}

    /// Paints one colour over what is there. `cover` says for the middle of each pixel in `where` how much of it, 0 to 1.
    template <class Cover, class Paint>
    void paint(const Box& where, const Cover& cover, const Paint& paint)
    {
        const int right = std::min(m_width, static_cast<int>(std::ceil(where.right))), bottom = std::min(m_height, static_cast<int>(std::ceil(where.bottom)));
        for (int row = std::max(0, static_cast<int>(where.top)); row < bottom; ++row)
            for (int column = std::max(0, static_cast<int>(where.left)); column < right; ++column) {
                const float x = static_cast<float>(column) + 0.5f, y = static_cast<float>(row) + 0.5f;
                if (const float share = std::clamp(cover(x, y), 0.0f, 1.0f); share > 0)
                    lay(m_pixels[row * m_width + column], paint(x, y), share);
            }
    }

    void fill(const Box& box, float radius, const Colour& colour)
    {
        paint(box.larger(1), [&](float x, float y) { return 0.5f - distance(box, radius, x, y); }, [&](float, float) { return colour; });
    }

    /// A shape that only says for every point whether it is in there. Each pixel asks at 16 of them.
    template <class Inside>
    void fill(const Box& where, const Inside& isInside, const Colour& colour)
    {
        constexpr int kFine = 4;
        const auto cover = [&](float x, float y) {
            int inside = 0;
            for (int i = 0; i < kFine * kFine; ++i)
                inside += isInside(x + (static_cast<float>(i % kFine) + 0.5f) / kFine - 0.5f, y + (static_cast<float>(i / kFine) + 0.5f) / kFine - 0.5f) ? 1 : 0;
            return static_cast<float>(inside) / (kFine * kFine);
        };
        paint(where, cover, [&](float, float) { return colour; });
    }

    Drawing finished() const
    {
        const auto byte = [](float value) { return static_cast<std::uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
        Drawing drawing{m_width, m_height, {}};
        drawing.pixels.reserve(m_pixels.size());
        for (const Pixel& pixel : m_pixels)
            drawing.pixels.push_back(byte(pixel.solid) << 24 | byte(pixel.colour.red) << 16 | byte(pixel.colour.green) << 8 | byte(pixel.colour.blue));
        return drawing;
    }

private:
    struct Pixel {
        Colour colour; ///< multiplied with `solid`
        float solid = 0;
    };

    static void lay(Pixel& pixel, const Colour& colour, float share)
    {
        const float left = 1 - share;
        pixel.colour = {colour.red * share + pixel.colour.red * left, colour.green * share + pixel.colour.green * left,
                        colour.blue * share + pixel.colour.blue * left};
        pixel.solid = share + pixel.solid * left;
    }

    int m_width, m_height;
    std::vector<Pixel> m_pixels;
};

} // namespace camera
