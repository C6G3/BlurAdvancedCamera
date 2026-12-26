#include "Mark.hpp"

namespace camera {
namespace {

// The colours of the game's own tiles.
constexpr Colour kEdge{0.18f, 0.64f, 1}, kGlass{0.024f, 0.07f, 0.23f}, kGlow{0.08f, 0.47f, 0.92f}, kCar{0.16f, 0.96f, 1};

/// The car on the tile of the showroom, from the front: whether there is something of it at this point. It is 312 wide, and 0 is its middle.
bool isCar(float x, float y)
{
    const float side = std::abs(x); // both sides are the same
    const auto box = [&](float left, float top, float right, float bottom, float radius) { return distance({left, top, right, bottom}, radius, side, y) < 0; };
    // As wide as that at its upper edge, and as that at its lower one.
    const auto slope = [&](float top, float bottom, float above, float below) { return y > top && y < bottom && side < above + (below - above) * (y - top) / (bottom - top); };
    const bool isRoof = slope(-110, -30, 80, 134) || box(-84, -114, 84, -80, 16), isMirror = box(116, -72, 158, -32, 20);
    const bool isBody = box(-156, -52, 156, 90, 26), isWheel = box(78, 44, 156, 116, 14);
    const bool isWindow = slope(-88, -44, 68, 100), isLamp = std::hypot(side - 106, y - 4) < 25, isGrille = box(-66, -10, 66, 18, 12);
    return (isRoof || isMirror || isBody || isWheel) && !isWindow && !isLamp && !isGrille;
}

} // namespace

Drawing drawCarMark(float scale)
{
    constexpr float kTile = 26, kWide = 18, kMargin = 1; // the margin: on the map it is hardly ever on whole pixels
    const float size = kTile * scale, margin = kMargin * scale, middle = margin + size / 2, unit = kWide * scale / 312;
    Canvas canvas(size + 2 * margin, size + 2 * margin);
    const Box tile{margin, margin, margin + size, margin + size};
    canvas.fill(tile, 5.5f * scale, kEdge);
    const Box inside = tile.larger(-1.6f * scale);
    canvas.paint(tile, [&](float x, float y) { return 0.5f - distance(inside, 4.2f * scale, x, y); },
                 [&](float, float y) { return mixed(kGlass, kGlow, std::pow(std::clamp(((y - tile.top) / size - 0.72f) / 0.28f, 0.0f, 1.0f), 1.6f)); });
    canvas.fill(tile, [&](float x, float y) { return isCar((x - middle) / unit, (y - middle) / unit); }, kCar);
    return canvas.finished();
}

} // namespace camera
