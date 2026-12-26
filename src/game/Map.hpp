#pragma once
// The round map on the race's display, and how the game brings its display to the screen: only what the plugin needs. The comments say where each
// thing is.

#include "Math.hpp"
#include "game/Addresses.hpp"

#include <cmath>
#include <cstddef>

namespace blur {

using camera::Vec3;

/// The game calls it "UIMiniMap". It is counted in the unit of all displays; the picture is 48 of them high.
struct Map {
    std::byte unknown000[0x24];
    Vec3 right, up, back; // 024  how it lies on the picture: it turns with the camera
    Vec3 place;           // 048  ... and where its middle is
    std::byte unknown054[0x40];
    float width, height;  // 094
    std::byte unknown09C[0xAC];
    float solid;          // 148  0 to 1, while the display fades in or out
    std::byte unknown14C[0x34];
    float arrowWidth, arrowHeight; // 180  those of the arrows that stand for cars
    float edge;           // 188  what is farther away from its middle is shown there: the share of its size
    std::byte unknown18C[0x70];
    Vec3 middle;          // 1FC  the place of the world that it shows there: that of the camera
    float metres;         // 208  so much of the world fits into its width
    int player;           // 20C  whose it is
    std::byte unknown210[4];
    bool showsMoreAtSpeed; // 214  750 m and more of the world. Otherwise it is 250 m, as in the arenas
};
static_assert(offsetof(Map, place) == 0x48 && offsetof(Map, width) == 0x94 && offsetof(Map, solid) == 0x148 && offsetof(Map, edge) == 0x188);
static_assert(offsetof(Map, middle) == 0x1FC && offsetof(Map, player) == 0x20C && offsetof(Map, showsMoreAtSpeed) == 0x214);

/// The camera that looks at the displays.
struct DisplayCamera {
    std::byte unknown00[0x84];
    float toPicture[4][4]; // 84  a place, and 1 as the fourth number, times this
};
static_assert(offsetof(DisplayCamera, toPicture) == 0x84);

inline const DisplayCamera& displayCamera() { return *reinterpret_cast<const DisplayCamera*>(address::kDisplayCamera); }

/// Something on the picture: from its middle, 1 is its right and its upper edge.
struct OnPicture {
    float x = 0, y = 0;
};

/// Where the map shows a place of the world.
inline OnPicture placeOn(const Map& map, const DisplayCamera& camera, const Vec3& world)
{
    float right = (world.x - map.middle.x) / map.metres, ahead = (world.z - map.middle.z) / map.metres;
    if (const float away = std::hypot(right, ahead), most = map.edge / 2; away > most) {
        right *= most / away;
        ahead *= most / away;
    }
    const Vec3 there = map.place + map.right * (right * map.width) + map.up * (ahead * map.height);
    const auto row = [&](int column) {
        const auto& m = camera.toPicture;
        return there.x * m[0][column] + there.y * m[1][column] + there.z * m[2][column] + m[3][column];
    };
    return {row(0) / row(3), row(1) / row(3)};
}

/// Something flat that a display will draw in this picture, in the order in which they come.
struct Shape {
    Vec3 place;          // 00
    float width, height; // 0C
    std::byte unknown14[0x6C];
};
static_assert(sizeof(Shape) == 0x80 && offsetof(Shape, width) == 0xC);

struct Shapes {
    std::byte unknown00[0xD4];
    const Shape* list; // D4
    std::byte unknownD8[8];
    int count;         // E0
};
static_assert(offsetof(Shapes, list) == 0xD4 && offsetof(Shapes, count) == 0xE0);

/// In the middle of the map is an arrow for the player, which points where his own car does. Right after the map was drawn this turns it
/// farther, by radians to the right.
inline void turnArrow(const Map& map, float right)
{
    auto& shapes = *reinterpret_cast<Shapes*>(address::kShapes);
    constexpr int kAfterIt = 1; // the rim of the map
    const int place = shapes.count - 1 - kAfterIt;
    if (place < 0 || shapes.list[place].width != map.arrowWidth || shapes.list[place].height != map.arrowHeight)
        return;
    shapes.count -= kAfterIt; // the game only turns the last one
    reinterpret_cast<void(__thiscall*)(Shapes*, float, float, float)>(address::kTurnShape)(&shapes, 0, 0, -right / camera::kRadians);
    shapes.count += kAfterIt;
}

} // namespace blur
