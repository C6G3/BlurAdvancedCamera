#pragma once
// What the game's cameras look like in its memory: only what the plugin needs. The comments say where each thing is.

#include "Math.hpp"
#include "game/Addresses.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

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

/// The camera of the photo mode.
struct PhotoCamera : Camera {
    std::byte unknown90[0x48];
    Vec3 velocity;            // D8  by the player's keys, metres per second
    std::byte unknownE4[0x28];
    std::uint32_t contacts;   // 10C how many things are in its way
    std::byte unknown110[0x10];
    Vec3 middle;              // 120 it may only go so far away from here
    Vec3 drive;               // 12C the car's movement: the world is blurred as if the camera went along with it
};
static_assert(offsetof(PhotoCamera, velocity) == 0xD8 && offsetof(PhotoCamera, contacts) == 0x10C && offsetof(PhotoCamera, middle) == 0x120);
static_assert(sizeof(PhotoCamera) == 0x138);

/// A display of the power-ups in the picture, see kShowPowerUps.
struct PowerUpDisplay {
    std::byte unknown000[0x70];
    Vec3 place;  // 70  of its middle: from the middle of the screen to the right, up, and to the back
    std::byte unknown07C[0x104];
    bool onCar;  // 180  the one on the car's tail
};
static_assert(offsetof(PowerUpDisplay, place) == 0x70 && offsetof(PowerUpDisplay, onCar) == 0x180);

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
    std::byte unknown00[0x14];
    PhotoCamera* photo; // 14  null while there is no photo mode
    std::byte unknown18[4];
    Player* players; // 1C
    std::byte unknown20[4];
    int playerCount; // 24
};
static_assert(offsetof(Cameras, photo) == 0x14 && offsetof(Cameras, playerCount) == 0x24);

/// A car on the track.
struct Vehicle {
    std::byte unknown000[0x10C];
    Vec3 right, up, forward; // 10C  how it stands
    Vec3 position;           // 130
    std::byte unknown13C[0xEC];
    const std::byte* motion; // 228  how it moves
    std::byte unknown22C[0x10];
    const void* ray;         // 23C  looks for walls
    std::byte unknown240[0x84];
    std::uint32_t driver;    // 2C4  his place in the list of drivers
    std::uint32_t body;      // 2C8  the number its parts have for bumping into things
    std::byte unknown2CC[4];
    std::uint32_t number;    // 2D0  which car it is
};
static_assert(offsetof(Vehicle, position) == 0x130 && offsetof(Vehicle, motion) == 0x228 && offsetof(Vehicle, ray) == 0x23C);
static_assert(offsetof(Vehicle, body) == 0x2C8 && offsetof(Vehicle, number) == 0x2D0);
inline constexpr std::size_t kSpeedInMotion = 0x98; ///< a Vec3 of the world, metres per second

/// How the skin of a figure is moved for one picture. For each of its bones: where the axes and the middle of the figure, as it
/// was made, are now.
struct Skin {
    struct Bone {
        Vec3 right, up, forward, middle;
    };
    static_assert(sizeof(Bone) == 0x30);

    std::uint32_t count;
    std::uint32_t room;
    Bone* bones;
};

struct Driver {
    std::byte unknown000[0xD34];
    std::byte* figure; // D34
};
static_assert(offsetof(Driver, figure) == 0xD34);
inline constexpr std::size_t kSkinInFigure = 0x80;

struct Drivers {
    std::byte unknown00[0x10];
    Driver** list; // 10  with holes
    std::byte unknown14[4];
    std::uint32_t count; // 18
};
static_assert(offsetof(Drivers, list) == 0x10 && offsetof(Drivers, count) == 0x18);

/// What the game knows about a car ("AmaxVehicle"). Places: right, up, forward.
struct CarRecord {
    std::byte unknown000[0x1B0];
    Vec3 driver;         // 1B0  where the driver's figure stands
    Vec3 steeringWheel;  // 1BC  seen from there
    std::byte unknown1C8[0x10];
    bool rightHandDrive; // 1D8
    std::byte unknown1D9[0x9F];
    const char* picture; // 278  the name of its picture in the menus. Only this is different for every car
};
static_assert(offsetof(CarRecord, driver) == 0x1B0 && offsetof(CarRecord, rightHandDrive) == 0x1D8 && offsetof(CarRecord, picture) == 0x278);

inline const Vehicle* vehicleOf(const Feed& feed)
{
    return reinterpret_cast<const Vehicle*(__cdecl*)(const std::uint32_t*)>(address::kVehicle)(&feed.vehicle);
}

inline const CarRecord* recordOf(std::uint32_t number)
{
    return reinterpret_cast<const CarRecord*(__thiscall*)(std::uintptr_t, std::uint32_t)>(address::kFindCar)(address::kCarList, number);
}

/// The skin of a car's driver, or null.
inline const Skin* driverOf(const Vehicle& vehicle)
{
    const auto* drivers = *reinterpret_cast<const Drivers* const*>(address::kDrivers);
    const Driver* driver = drivers != nullptr && vehicle.driver < drivers->count ? drivers->list[vehicle.driver] : nullptr;
    return driver != nullptr && driver->figure != nullptr ? reinterpret_cast<const Skin*>(driver->figure + kSkinInFigure) : nullptr;
}

/// What is left out of a figure, in any combination.
enum Part : unsigned {
    kHead = 1,
    kArms = 2, ///< with the hands
    kBody = 4, ///< with the legs and the belts
};

inline constexpr std::uint32_t kDriverBones = 32; ///< every driver has the same: igm_driver_ml.skeleton

/// Leaves parts of a driver out of this picture. The skin of a bone all goes to one point, and those points are inside of
/// what is still there: in the collar, or where the arms begin. Without the body they are all on the line between these two,
/// so that the skin in between has no area either.
inline void hide(const Skin& skin, unsigned parts)
{
    enum : std::uint32_t { kRoot = 0, kNeck = 12, kLeftShoulder, kRightShoulder, kSkull, kCrown, kLeftArm, kRightArm = 23, kRightLeg = 29 };
    if (skin.count != kDriverBones || skin.bones == nullptr)
        return;
    const auto now = [&skin](std::uint32_t bone, const Vec3& asMade) {
        const Skin::Bone& moved = skin.bones[bone];
        return moved.right * asMade.x + moved.up * asMade.y + moved.forward * asMade.z + moved.middle;
    };
    const auto shrink = [&skin](std::uint32_t first, std::uint32_t end, const Vec3& point) {
        for (std::uint32_t bone = first; bone < end; ++bone)
            skin.bones[bone] = {{}, {}, {}, point};
    };
    const Vec3 left = now(kLeftArm, {0.165f, 1.372f, -0.04f}), right = now(kRightArm, {-0.165f, 1.372f, -0.04f});
    const Vec3 collar = (parts & kBody) != 0 ? (left + right) * 0.5f : now(kNeck, {0, 1.433f, -0.052f});
    if ((parts & kHead) != 0)
        shrink(kSkull, kLeftArm, collar);
    if ((parts & kArms) != 0) {
        shrink(kLeftArm, kRightArm, left);
        shrink(kRightArm, kRightLeg, right);
    }
    if ((parts & kBody) != 0) {
        shrink(kRoot, kLeftShoulder, collar);
        shrink(kLeftShoulder, kRightShoulder, left);
        shrink(kRightShoulder, kSkull, right);
        shrink(kRightLeg, kDriverBones, collar);
    }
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

/// One of the things the game shows on top of each other: the race's display, a menu, a message.
struct Screen {
    char file[0x204]; ///< its script: "Ingame\\HUD.lua"
    int state;        // 204
};
static_assert(offsetof(Screen, state) == 0x204);
enum ScreenState { kNoScreen = 0, kNoScreenYet = 1, kScreenOpens = 3, kScreenIsOpen = 4 }; ///< the others: it closes

/// What is on the screen during a race.
enum class Shown {
    Race,      ///< its own display, and nothing in front of it
    Break,     ///< a menu, a message or the photo mode
    Something, ///< the race is over, or there is none
};

inline Shown whatIsShown()
{
    struct Screens {
        int current;
        const Screen* const* layers;
    };
    const auto* clock = *reinterpret_cast<const std::byte* const*>(address::kClock);
    const Screen* const* layers = reinterpret_cast<const Screens*>(address::kScreens)->layers;
    if (clock == nullptr || layers == nullptr || layers[0] == nullptr)
        return Shown::Something;
    if (*reinterpret_cast<const int*>(clock + address::kPausesInClock) > 0)
        return Shown::Break;
    constexpr std::string_view kInRace = "ingame\\", kRace = "ingame\\hud.lua";
    if (_strnicmp(layers[0]->file, kInRace.data(), kInRace.size()) != 0)
        return Shown::Something;
    const bool isRace = _strnicmp(layers[0]->file, kRace.data(), kRace.size() + 1) == 0;
    const bool isOpen = layers[0]->state == kScreenOpens || layers[0]->state == kScreenIsOpen;
    const bool isMessage = layers[1] != nullptr && layers[1]->state != kNoScreen && layers[1]->state != kNoScreenYet;
    return isRace && isOpen && !isMessage ? Shown::Race : Shown::Break;
}

/// Shows what the game writes and draws on the picture, menus as well, or leaves it out.
inline void showDisplays(bool shown)
{
    reinterpret_cast<void(__thiscall*)(std::uintptr_t, bool)>(address::kSetSwitch)(address::kDisplaysOn, shown);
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
