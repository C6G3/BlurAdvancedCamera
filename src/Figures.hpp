#pragma once
// The figures of drivers that aren't where the game has them: those of players who are outside or in another car, a driver whose wheel somebody
// has taken, and somebody who drives for the player. Also leaves out of a figure what the player would see from the inside.

#include "Body.hpp"
#include "Math.hpp"
#include "game/Cameras.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <optional>

namespace camera {

/// Where somebody is: at the wheel of a car, on one of its other seats, or on his feet.
enum class Place : std::uint8_t { Wheel, Seat, Foot };
enum class Seat : std::uint8_t { Wheel, Front, RearRight, RearLeft };

/// Where a seat is, seen from the car, when its driver has something at `driver`; and whether that is the other side of the car.
Vec3 onSeat(Seat seat, const Vec3& driver);
bool isMirrored(Seat seat, bool driverIsRight);

/// Everybody has a number here, that of the car the game has him in: blur::Vehicle::driver.
class Figures {
public:
    static constexpr std::uint32_t kMost = 20; ///< cars in a race

    /// After this, everybody is where the game has him, until something else is said; and that comes into the game with finish().
    void begin();
    void stand(std::uint32_t who, const Vec3& place, const Axes& axes, const Bones& bones);
    /// He sits in this car, as its own driver does.
    void sit(std::uint32_t who, const blur::Vehicle& car, Seat seat);
    /// Something may have to be left out of him, though he is where the game has him.
    void watch(std::uint32_t who);
    void finish();
    /// The race is over.
    void forget();

    /// The game has worked out how a skin is moved. Comes from several threads.
    void onSkin(const blur::Skin& skin);
    /// Leaves parts (blur::Part) out of one of them, and shows the others whole.
    void hide(std::uint32_t who, unsigned parts);

private:
    struct Actor {
        blur::Driver* driver = nullptr;   ///< in this picture
        const blur::Drawn* car = nullptr; ///< the one he sits in by the game
        bool matters = false;             ///< for this picture
        bool isAway = false;
        blur::Drawn stand{};              ///< what he takes for his car then
        std::optional<Bones> posture;     ///< his own, or that of the driver of this car on this seat:
        std::uint32_t host = 0;
        Seat seat = Seat::Wheel;
        std::optional<Bones> asDriver;    ///< how the game moves him
        unsigned hidden = 0;
    };

    static void comeBack(Actor& actor);
    Bones bonesOf(const Actor& actor) const;
    void dress(const Actor& actor, const blur::Skin& skin) const;

    std::array<Actor, kMost> m_actors; ///< they never move in memory: the game keeps the address of `stand`
    std::array<std::atomic<const blur::Skin*>, kMost> m_skins{};
    std::mutex m_mutex;
};

} // namespace camera
