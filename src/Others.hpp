#pragma once
// The other players of a race over a network, while they aren't at the wheels of their own cars. Their plugins say again and again where they are
// (Talk.hpp), and this makes something even of it. It also knows who may drive which car. Knows nothing about the running game.
//
// Nobody asks anybody for anything: everybody only says what he does himself, and all come to the same answer from that. A car always moves on
// the PC of its own player; whoever else drives it only sends his steering there.

#include "Body.hpp"
#include "Figures.hpp"
#include "Math.hpp"

#include <array>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace camera {

/// What a player says about himself. The cars have the numbers in it that they have on every PC; a player's own has his.
struct Report {
    Place place = Place::Wheel;
    Seat seat = Seat::Wheel;
    std::uint8_t car = 0;      ///< the one he is in, or was in last
    bool lends = false;        ///< others may drive his own while he isn't at its wheel

    // On foot:
    Vec3 at, velocity;
    float yaw = 0;
    float steps = 0;           ///< how fast Movement::phase goes, for one second. Backwards it is less than 0
    Movement movement;
};

/// How he drives a car that moves on another PC.
struct Steering {
    std::uint8_t car = 0;
    bool handbrake = false;
    float throttle = 0, brake = 0; ///< 0 to 1
    float steering = 0, lean = 0;  ///< -1 to 1
};

class Others {
public:
    /// One of them, as the game knows him.
    struct Known {
        std::uint8_t number = 0; ///< his, and that of his car
        std::uint32_t car = 0;   ///< ... which is this one here: blur::Vehicle::driver
        std::string name;        ///< UTF-8
    };
    struct One : Known {
        bool isHeard = false; ///< he has this plugin, and it has said something lately
        Report said;
        // On foot, without the jerks of the network:
        Vec3 at, velocity;
        float yaw = 0;
        Movement movement;
        float seen = 0;       ///< 0 to 1: how much there is to see of his name

        /// He is away from the wheel of his own car.
        bool isOut() const { return isHeard && !(said.place == Place::Wheel && said.car == number); }
        bool isOnFoot() const { return isHeard && said.place == Place::Foot; }
        /// He sits in this car, or drives it. Never at the wheel of his own: there he is where the game has him.
        bool isIn(std::uint8_t which) const { return isOut() && said.place != Place::Foot && said.car == which; }
    };

    /// Something has come from this player, the so-manieth that he has sent. Older news that come late don't count.
    void hear(std::uint8_t player, std::uint16_t count, const Report& report);
    void hear(std::uint8_t player, std::uint16_t count, const Steering& steering);

    /// The player who sits here: his number, and the car that he drives. Where that isn't his own, the others may see it differently.
    struct Self {
        std::uint8_t number = 0;
        std::optional<std::uint8_t> drives;
    };

    /// Once per picture. `known`: the other players of this race. Alone there are none.
    void update(float seconds, const Self& self, const std::vector<Known>& known);
    void forget();

    std::vector<One>& all() { return m_all; }
    const std::vector<One>& all() const { return m_all; }

    /// One of them by his number, which is also that of his car. Null: it is this player, or no player at all.
    const One* player(std::uint8_t number) const;
    /// Another player who has taken the wheel of a car that isn't his own. When two have done so at the same moment, it is the one with the lower
    /// number; that counts for this player as well.
    const One* guestAt(std::uint8_t car) const;
    /// May the player here take the wheel of this car, or go on driving it? His own is always his. `mover`: a computer's car, and the player on
    /// whose PC it moves; he has to know that somebody else may steer it.
    bool mayDrive(std::uint8_t car, std::optional<std::uint8_t> mover = {}) const;
    /// Which seat he really has in the car that he is in: the one next to the wheel, when he had taken that and its owner is back.
    Seat seatOf(const One& one) const;

    /// Whether another player is at the wheel of this car, see guestAt(), and what he does with it, unless he has said nothing for a while.
    /// Comes from any thread.
    struct Wheel {
        bool isTaken = false;
        std::optional<Steering> steering;
    };
    Wheel wheelOf(std::uint8_t car) const;

private:
    struct Heard {
        std::optional<Report> report;
        std::optional<Steering> steering;
        float sinceReport = 0, sinceSteering = 0; ///< seconds
        std::uint16_t reports = 0, steerings = 0; ///< the count of the last one
        bool isNew = false;
    };

    static bool isLate(std::uint16_t count, std::uint16_t last, float since);
    static void soften(One& one, const Heard& heard, float seconds, bool isNew);

    std::vector<One> m_all;
    Self m_self;
    mutable std::mutex m_mutex; ///< for what comes from other threads:
    std::array<Heard, 64> m_heard; ///< by their numbers
    std::array<std::optional<std::uint8_t>, 64> m_guests; ///< the player at the wheel of the car with this number, see guestAt()
};

} // namespace camera
