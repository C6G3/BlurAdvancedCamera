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
    std::byte unknown60[0x3C];
    float seconds;             // 9C  since the picture before
};
static_assert(offsetof(Camera, position) == 0x2C && offsetof(Camera, fieldOfView) == 0x58 && offsetof(Camera, seconds) == 0x9C);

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
    std::byte unknown22C[0xA4];
    std::uint32_t number;    // 2D0  which car it is
};
static_assert(offsetof(Vehicle, position) == 0x130 && offsetof(Vehicle, motion) == 0x228 && offsetof(Vehicle, number) == 0x2D0);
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

/// What looks for walls between two points.
struct Ray {
    std::uintptr_t methods = address::kRayMethods;
    const void* walls = nullptr;
    int kind = 0;
};

inline const Vehicle* vehicleOf(const Feed& feed)
{
    return reinterpret_cast<const Vehicle*(__cdecl*)(const std::uint32_t*)>(address::kVehicle)(&feed.vehicle);
}

inline const CarRecord* recordOf(std::uint32_t number)
{
    return reinterpret_cast<const CarRecord*(__thiscall*)(std::uintptr_t, std::uint32_t)>(address::kFindCar)(address::kCarList, number);
}

/// What one can bump into on the track, or null when there is none.
inline const void* walls()
{
    const auto* game = *reinterpret_cast<const std::byte* const*>(address::kGame);
    const auto* race = game != nullptr ? *reinterpret_cast<const std::byte* const*>(game + address::kRaceOffset) : nullptr;
    const auto* part = race != nullptr ? *reinterpret_cast<const std::byte* const*>(race + address::kRacePartOffset) : nullptr;
    const auto* track = part != nullptr ? reinterpret_cast<const std::byte*(__thiscall*)(const void*)>(address::kTrack)(part) : nullptr;
    return track != nullptr ? *reinterpret_cast<const void* const*>(track + address::kWallsOffset) : nullptr;
}

inline float freeWay(const Ray& ray, const Vec3& from, const Vec3& to, float thickness)
{
    using Function = float(__thiscall*)(const Ray*, const Vec3*, const Vec3*, float, Vec3*, int, const void*);
    return reinterpret_cast<Function>(address::kFreeWay)(&ray, &from, &to, thickness, nullptr, 0, nullptr);
}

inline void setView(Feed& feed, int view, float seconds)
{
    reinterpret_cast<void(__thiscall*)(Feed*, int, float)>(address::kSetView)(&feed, view, seconds);
}

inline void forgetMovement(Camera& camera) { reinterpret_cast<void(__thiscall*)(Camera*)>(address::kForgetMovement)(&camera); }

/// Did the player just press the game's own button for the camera?
inline bool cameraButtonPressed(const Feed& feed)
{
    void* input = reinterpret_cast<void*(__thiscall*)(const Feed*)>(address::kInputOf)(&feed);
    const auto pressed = reinterpret_cast<bool(__thiscall*)(void*, int)>(address::kPressed);
    return input != nullptr && pressed(input, address::kButtonCamera) && !pressed(input, address::kButtonMenu);
}

} // namespace blur
