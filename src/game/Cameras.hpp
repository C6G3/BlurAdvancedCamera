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
    Feed* otherFeed; // 0C  for the mirror, maybe null
    std::uint32_t vehicle; // 10  the number of the car his cameras follow
    std::byte unknown14[8];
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

/// How a car moves.
struct Physics {
    std::byte unknown00[0xC];
    int driver; // 0C  who drives it: Drives
};
enum Drives { kPlayer = 0, kComputer = 1, kOtherPc = 2 };

/// The soft shadow below a car. The game lays it over everything that is low there, and that is also the lower half of the car's own cabin.
struct Shadow {
    std::uintptr_t functions; // 00
    std::byte unknown04[0xEC];
    std::uint32_t pictures;   // F0  in which it is drawn, one bit each. 0x10 is that of the first player
};
static_assert(offsetof(Shadow, pictures) == 0xF0);

/// A car on the track.
struct Vehicle {
    std::byte unknown000[0x10C];
    Vec3 right, up, forward; // 10C  how it stands
    Vec3 position;           // 130
    std::byte unknown13C[0xEC];
    const std::byte* motion; // 228  how it moves
    std::byte unknown22C[0xC];
    const Physics* physics;  // 238
    const void* ray;         // 23C  looks for walls
    std::byte unknown240[0x84];
    std::uint32_t driver;    // 2C4  its place among the cars of the race, and its driver's in the list of drivers
    std::uint32_t body;      // 2C8  the number its parts have for bumping into things
    std::byte unknown2CC[4];
    std::uint32_t number;    // 2D0  which car it is
    std::byte unknown2D4[0x3FC];
    Shadow* shadow;          // 6D0  maybe null
};
static_assert(offsetof(Vehicle, position) == 0x130 && offsetof(Vehicle, motion) == 0x228 && offsetof(Vehicle, ray) == 0x23C);
static_assert(offsetof(Vehicle, body) == 0x2C8 && offsetof(Vehicle, number) == 0x2D0 && offsetof(Vehicle, shadow) == 0x6D0);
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

/// A car as it is drawn: what a driver's figure needs of it.
struct Drawn {
    Vec3 right, up, forward; // 00
    Vec3 position;           // 24
    std::byte unknown30[0x18];
    Vec3 velocity;           // 48
    Vec3 acceleration;       // 54
    std::byte unknown60[0xA0];
};
static_assert(sizeof(Drawn) == 0x100 && offsetof(Drawn, velocity) == 0x48);

/// How something is drawn.
struct Drawable {
    std::byte unknown00[0x48];
    std::uint32_t pictures; // 48  in which: 0xF0 are those of the four players. Its meshes have the same number, so it isn't enough to change it here
};
static_assert(offsetof(Drawable, pictures) == 0x48);

/// All players see it, whatever has hidden it.
inline void show(Drawable& drawable) { reinterpret_cast<void(__thiscall*)(Drawable*, std::uint32_t)>(address::kShowInPictures)(&drawable, 0xF0); }

struct Driver {
    std::byte unknown000[0xCF0];
    Drawable* drawable; // CF0  the game takes him out of the pictures while his car is see-through
    std::byte unknownCF4[0x30];
    Vec3 seat;         // D24  where his figure is in the car
    std::byte unknownD30[4];
    std::byte* figure; // D34
    const Drawn* car;  // D38  the one he sits in. The game says so for every movement of it
    bool mayRest;      // D3C  he only moves in front of the camera, and not farther away than 10 m. False: always, but the game sets it again
};
static_assert(offsetof(Driver, drawable) == 0xCF0 && offsetof(Driver, seat) == 0xD24 && offsetof(Driver, figure) == 0xD34 && offsetof(Driver, mayRest) == 0xD3C);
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

/// The car behind a number, or null when it is gone.
inline const Vehicle* vehicleOf(std::uint32_t number) { return reinterpret_cast<const Vehicle*(__cdecl*)(const std::uint32_t*)>(address::kVehicle)(&number); }
inline const Vehicle* vehicleOf(const Feed& feed) { return vehicleOf(feed.vehicle); }

inline const CarRecord* recordOf(std::uint32_t number)
{
    return reinterpret_cast<const CarRecord*(__thiscall*)(std::uintptr_t, std::uint32_t)>(address::kFindCar)(address::kCarList, number);
}

/// A driver by his place in the list, or null.
inline Driver* driverAt(std::uint32_t place)
{
    const auto* drivers = *reinterpret_cast<const Drivers* const*>(address::kDrivers);
    return drivers != nullptr && place < drivers->count ? drivers->list[place] : nullptr;
}

/// His skin, or null.
inline const Skin* skinOf(const Driver& driver) { return driver.figure != nullptr ? reinterpret_cast<const Skin*>(driver.figure + kSkinInFigure) : nullptr; }

/// The cars of a race.
struct Race {
    struct Entry {
        std::uint32_t vehicle; ///< its number, see kVehicle
        std::byte unknown04[12];
    };
    struct Seat {
        std::int8_t car, controller;
    };

    std::byte unknown000[0x64];
    Entry cars[19];     // 064  there can be one more
    std::byte unknown194[0xC];
    int count;          // 1A0
    std::byte unknown1A4[0x148];
    Seat players[4];    // 2EC  which car each player on this PC has
    int playerCount;    // 2F4
};
static_assert(offsetof(Race, count) == 0x1A0 && offsetof(Race, players) == 0x2EC && offsetof(Race, playerCount) == 0x2F4);
inline constexpr std::uintptr_t kSceneInClock = 0xC90, kWorldInScene = 0x30, kRaceInWorld = 0xA10, kPostInWorld = 0x9FC;

/// The world of a race, or null.
inline const std::byte* world()
{
    const auto next = [](const std::byte* from, std::uintptr_t offset) { return from != nullptr ? *reinterpret_cast<const std::byte* const*>(from + offset) : nullptr; };
    return next(next(*reinterpret_cast<const std::byte* const*>(address::kClock), kSceneInClock), kWorldInScene);
}

inline const Race* race()
{
    const std::byte* all = world();
    return all != nullptr ? *reinterpret_cast<const Race* const*>(all + kRaceInWorld) : nullptr;
}

/// What cars are told.
struct Message {
    std::uint32_t kind, size;
};
enum MessageKind : std::uint32_t { kPlayerSteers = 0x01992002, kComputerSteers = 0x01992003, kComputerBegins = 0x01992009, kComputerEnds = 0x0199200A };

/// kPlayerSteers and kComputerSteers.
struct Controls : Message {
    float throttle, brake; // 08  0 to 1
    float steering;        // 10  -1 to 1, to the right
    float lean;            // 14
    bool handbrake;        // 18
    std::byte unknown19[7];
    Vec3 push, turn;       // 20  how the computer's cars are helped along
};
static_assert(sizeof(Controls) == 0x38 && offsetof(Controls, handbrake) == 0x18 && offsetof(Controls, push) == 0x20);

/// Looks after a car, see kLookAfterCar.
struct Rescue {
    std::byte unknown00[0x2C];
    std::uint32_t car; // 2C  Vehicle::driver
};
static_assert(offsetof(Rescue, car) == 0x2C);

/// All that it has counted so far begins at 0 again, as after a rescue.
inline void forgetTrouble(Rescue& rescue)
{
    auto* all = reinterpret_cast<std::byte*>(&rescue);
    for (const std::size_t seconds : {0x44, 0x48, 0x50, 0x78, 0x7C, 0x88, 0x8C, 0x94, 0xBC, 0xC0})
        *reinterpret_cast<float*>(all + seconds) = 0;
    for (const std::size_t flag : {0x55, 0x5C, 0x80})
        all[flag] = std::byte{0};
}

/// Whether the first player sees the shadow of a car. All others go on seeing it, and the mirrors do.
inline void showShadow(const Vehicle& vehicle, bool isSeen)
{
    constexpr std::uint32_t kFirstPlayer = 0x10;
    Shadow* const shadow = vehicle.shadow;
    if (shadow == nullptr || shadow->functions != address::kFunctionsOfShadow)
        return;
    if (isSeen != ((shadow->pictures & kFirstPlayer) != 0))
        shadow->pictures ^= kFirstPlayer;
}

/// Hands the player's own car to a computer driver, or back to the player.
inline void letComputerDrive(const Vehicle& vehicle, bool drives)
{
    const std::byte* post = world();
    for (const std::uintptr_t offset : {kPostInWorld, std::uintptr_t{0x5C}, std::uintptr_t{0x20}})
        post = post != nullptr ? *reinterpret_cast<const std::byte* const*>(post + offset) : nullptr;
    if (post == nullptr)
        return;
    struct {
        Message message;
        std::uint8_t car;
    } const says{{drives ? kComputerBegins : kComputerEnds, 0xC}, static_cast<std::uint8_t>(vehicle.driver)};
    reinterpret_cast<void(__thiscall*)(const void*, const void*, int)>(address::kTellAll)(post, &says, -1);
}

inline Cameras* camerasOfRace() { return reinterpret_cast<Cameras*(__cdecl*)()>(address::kCamerasOfRace)(); }

/// The first player's cameras follow this car from now on.
inline void follow(Cameras& cameras, std::uint32_t vehicle)
{
    Player& player = cameras.players[0];
    player.vehicle = vehicle;
    for (Feed* feed : {player.feed, player.otherFeed})
        if (feed != nullptr)
            reinterpret_cast<void(__thiscall*)(Feed*)>(address::kResetFeed)(feed);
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

/// What counts for a ray. Everything in the world says what it bumps into, and of what kind it is.
struct Walls {
    std::uint32_t unknown00 = 0xFFFFFFFF;
    std::uint32_t as = kCamera; ///< what bumps into one of these: Bumps
    std::uint32_t notThisBody;
    std::uint32_t unknown0C = 0, unknown10 = 0, unknown14 = 0xFFFFFFFF;
    std::uint32_t kinds = 0xFFFFFFE1; ///< 2 are cars, 4 crates, fences and other things that give way
    bool theOpposite = false;

    enum Bumps : std::uint32_t { kCar = 1, kCamera = 0x40 };
};
inline float askRay(const void* ray, const Vec3* from, const Vec3* to, float thickness, Vec3* normal, const Walls* walls)
{
    using Function = float(__thiscall*)(const void*, const Vec3*, const Vec3*, float, Vec3*, int, const Walls*);
    constexpr int kEverything = 0; // 1: only the track itself, without all that stands on it
    return reinterpret_cast<Function>(address::kFreeWay)(ray, from, to, thickness, normal, kEverything, walls);
}

/// How much of the way from one point to another is free for a camera of this car, 0 to 1. Cars don't count, and neither
/// does what lies around loose: the game's own camera behind the car asks with the same numbers.
inline float freeWay(const Vehicle& vehicle, const Vec3& from, const Vec3& to)
{
    constexpr float kThickness = 0.35f; // metres: so far the camera keeps from them
    const Walls walls{.notThisBody = vehicle.body};
    return vehicle.ray != nullptr ? askRay(vehicle.ray, &from, &to, kThickness, nullptr, &walls) : 1.0f;
}

/// The same for somebody on foot: all that a car would bump into is in his way, the cars as well, but not the one with the body `except`.
/// `normal` is where the surface points that is there.
inline float freeForBody(const Vehicle& vehicle, const Vec3& from, const Vec3& to, Vec3& normal, std::uint32_t except = 0)
{
    const Walls all{.as = Walls::kCar | Walls::kCamera, .notThisBody = except, .kinds = 0xFFFFFFF7};
    return vehicle.ray != nullptr ? askRay(vehicle.ray, &from, &to, 0, &normal, &all) : 1.0f;
}

/// ... and for the camera behind him. It sees over cars that drive by.
inline float freeBehindBody(const Vehicle& vehicle, const Vec3& from, const Vec3& to, bool carsCount)
{
    constexpr float kThickness = 0.2f; // less than he keeps from a wall himself
    const Walls all{.as = Walls::kCar | Walls::kCamera, .notThisBody = 0, .kinds = carsCount ? 0xFFFFFFF7 : 0xFFFFFFF5};
    return vehicle.ray != nullptr ? askRay(vehicle.ray, &from, &to, kThickness, nullptr, &all) : 1.0f;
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
