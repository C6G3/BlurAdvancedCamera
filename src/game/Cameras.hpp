#pragma once
// What the game's cameras look like in its memory: only what the plugin needs. The comments say where each thing is.

#include "Math.hpp"
#include "game/Addresses.hpp"

#include <cstddef>
#include <cstdint>

namespace blur {

using camera::Quaternion;
using camera::Vec3;

/// Every camera of the game begins like this.
struct Camera {
    std::byte unknown00[0x2C];
    Vec3 position;             // 2C
    Quaternion withoutShaking; // 38
    Quaternion turn;           // 48  what the picture shows
    float fieldOfView;         // 58  radians
    float nearBorder;          // 5C  what is nearer isn't drawn. 0: the game chooses, about 0.12 m
    std::byte unknown60[0x10];
    Vec3 lastPosition;         // 70  the picture before. How far the camera has moved since is how much things blur
    Quaternion lastTurn;       // 7C
    float lastFieldOfView;     // 8C
};
static_assert(offsetof(Camera, position) == 0x2C && offsetof(Camera, fieldOfView) == 0x58 && offsetof(Camera, lastFieldOfView) == 0x8C);

/// The cameras of one player on his car. The game calls it "VehicleFeed".
struct Feed {
    std::byte unknown00[0x2C];
    std::uint32_t vehicle; // 2C  the number behind which the car is
    Camera* shown;         // 30  what comes out: one of the others, or a mixture while it changes
    std::byte unknown34[0x10];
    Camera* onBonnet;      // 44
    Camera* behind;        // 48
    int view;              // 4C  0 behind the car, 1 on the bonnet
    std::byte unknown50[4];
    float stickRight;      // 54  the controller's right stick; looking back is 0 and -1
    float stickAhead;      // 58
    std::byte unknown5C[0x34];
    bool mayChange;        // 90  false while the game shows a scene of its own, such as a wreck
    bool isShown;          // 91  false in the photo mode
};
static_assert(offsetof(Feed, shown) == 0x30 && offsetof(Feed, view) == 0x4C && offsetof(Feed, mayChange) == 0x90);

struct Player {
    std::byte unknown00[8];
    Feed* feed; // 08
    std::byte unknown0C[0x10];
};
static_assert(sizeof(Player) == 0x1C);

struct Cameras {
    std::byte unknown00[0x1C];
    Player* players; // 1C
    std::byte unknown20[4];
    int playerCount; // 24
};
static_assert(offsetof(Cameras, playerCount) == 0x24);

/// A car on the track.
struct Vehicle {
    std::byte unknown000[0x10C];
    Vec3 right, up, forward; // 10C  how it stands
    Vec3 position;           // 130
    std::byte unknown13C[0xEC];
    const std::byte* motion; // 228  how it moves
    std::byte unknown22C[0x10];
    const void* ray;         // 23C  looks for walls
    std::byte unknown240[0x88];
    std::uint32_t body;      // 2C8  the number its parts have for bumping into things
    std::byte unknown2CC[4];
    std::uint32_t number;    // 2D0  which car it is
};
static_assert(offsetof(Vehicle, position) == 0x130 && offsetof(Vehicle, motion) == 0x228 && offsetof(Vehicle, ray) == 0x23C);
static_assert(offsetof(Vehicle, body) == 0x2C8 && offsetof(Vehicle, number) == 0x2D0);
inline constexpr std::size_t kSpeedInMotion = 0x98; ///< a Vec3 of the world, metres per second

/// What the game knows about a car ("AmaxVehicle"). Places: right, up, forward.
struct CarRecord {
    std::byte unknown000[0x1B0];
    Vec3 driver;        // 1B0  where the driver's figure stands
    Vec3 steeringWheel; // 1BC  seen from there
    std::byte unknown1C8[0x10];
    bool rightHandDrive; // 1D8
};
static_assert(offsetof(CarRecord, driver) == 0x1B0 && offsetof(CarRecord, rightHandDrive) == 0x1D8);

inline const Vehicle* vehicleOf(const Feed& feed)
{
    return reinterpret_cast<const Vehicle*(__cdecl*)(const std::uint32_t*)>(address::kVehicle)(&feed.vehicle);
}

inline const CarRecord* recordOf(std::uint32_t number)
{
    return reinterpret_cast<const CarRecord*(__thiscall*)(std::uintptr_t, std::uint32_t)>(address::kFindCar)(address::kCarList, number);
}

/// How much of the way from one point to another is free for a camera of this car, 0 to 1. Cars don't count, and neither
/// does what lies around loose: the game's own camera behind the car asks with the same numbers.
inline float freeWay(const Vehicle& vehicle, const Vec3& from, const Vec3& to)
{
    struct Walls {
        std::uint32_t unknown00 = 0xFFFFFFFF, unknown04 = 0x40;
        std::uint32_t notThisBody;
        std::uint32_t unknown0C = 0, unknown10 = 0, unknown14 = 0xFFFFFFFF;
        std::uint32_t kinds = 0xFFFFFFE1;
        bool theOpposite = false;
    };
    constexpr float kThickness = 0.35f; // metres: so far the camera keeps from them
    if (vehicle.ray == nullptr)
        return 1;
    const Walls walls{.notThisBody = vehicle.body};
    using Function = float(__thiscall*)(const void*, const Vec3*, const Vec3*, float, Vec3*, int, const Walls*);
    return reinterpret_cast<Function>(address::kFreeWay)(vehicle.ray, &from, &to, kThickness, nullptr, 0, &walls);
}

/// The answers to kViewOf and kSoundOfView for the camera on the bonnet.
inline constexpr int kViewOnBonnet = 1, kSoundOnBonnet = 4;

inline void setView(Feed& feed, int view, float seconds)
{
    reinterpret_cast<void(__thiscall*)(Feed*, int, float)>(address::kSetView)(&feed, view, seconds);
}

/// Did the player just press the game's own button for the camera?
inline bool cameraButtonPressed(const Feed& feed)
{
    void* input = reinterpret_cast<void*(__thiscall*)(const Feed*)>(address::kInputOf)(&feed);
    const auto pressed = reinterpret_cast<bool(__thiscall*)(void*, int)>(address::kPressed);
    return input != nullptr && pressed(input, address::kButtonCamera) && !pressed(input, address::kButtonMenu);
}

} // namespace blur
