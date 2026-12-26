#pragma once
// The figures of drivers that aren't where the game has them: the player's own one outside or on another seat, the driver whose wheel he
// has taken, and somebody who drives for him. Also leaves out of a figure what the player would see from the inside.

#include "Body.hpp"
#include "Math.hpp"
#include "game/Cameras.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <optional>

namespace camera {

enum class Seat { Wheel, Front, RearRight, RearLeft };

/// Where a seat is, seen from the car, when its driver has something at `driver`; and whether that is the other side of the car.
Vec3 onSeat(Seat seat, const Vec3& driver);
bool isMirrored(Seat seat, bool driverIsRight);

class Figures {
public:
    /// The player; the driver of the car that he sees, if that isn't his own; and the one who drives for him.
    enum Who : std::size_t { kPlayer, kHost, kChauffeur, kWho };

    /// Who they are, by their numbers (Vehicle::driver). After this, everybody is where the game has him, until something else is said; and that
    /// comes into the game with finish().
    void begin(const std::array<std::optional<std::uint32_t>, kWho>& numbers);
    void stand(Who who, const Vec3& place, const Axes& axes, const Bones& bones);
    /// He sits in this car, which is that of the player or of the host, as its driver does.
    void sit(Who who, const blur::Vehicle& car, Seat seat);
    void finish();
    /// The race is over.
    void forget();

    /// The game has worked out how a skin is moved. Comes from several threads.
    void onSkin(const blur::Skin& skin);
    /// Leaves parts (blur::Part) out of one of them, and shows the others whole.
    void hide(Who who, unsigned parts);

private:
    struct Actor {
        std::optional<std::uint32_t> number;
        blur::Driver* driver = nullptr;   ///< in this picture
        const blur::Drawn* car = nullptr; ///< the one he sits in by the game
        bool isAway = false;
        blur::Drawn stand{};              ///< what he takes for his car then
        std::optional<Bones> posture;     ///< his own, or that of a driver on this seat:
        Who host = kPlayer;
        Seat seat = Seat::Wheel;
        std::optional<Bones> asDriver;    ///< how the game moves him
        unsigned hidden = 0;
    };

    void comeBack(Actor& actor);
    Bones bonesOf(const Actor& actor) const;
    void dress(const Actor& actor, const blur::Skin& skin) const;

    std::array<Actor, kWho> m_actors; ///< they never move in memory: the game keeps the address of `stand`
    std::array<std::atomic<const blur::Skin*>, kWho> m_skins{};
    std::mutex m_mutex;
};

} // namespace camera
