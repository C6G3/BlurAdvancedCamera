#pragma once
// Where the player is: at the wheel of his car or of another one, on one of the other seats, or outside on his feet. Lets the cameras
// follow, passes his keys on to the car he drives, and says where the figures of the drivers are meanwhile. In a race with others the same for
// them, as far as they say it: see Others.

#include "Figures.hpp"
#include "Input.hpp"
#include "Others.hpp"
#include "Settings.hpp"
#include "Views.hpp"
#include "Walker.hpp"
#include "game/Cameras.hpp"

#include <array>
#include <atomic>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace camera {

class Trip {
public:
    using Place = camera::Place;

    Trip();

    /// Who else is in this race, over a network.
    struct Session {
        std::uint8_t own = 0; ///< the player's number
        std::vector<Others::Known> players;
    };

    /// Once per picture, after the cars have moved and before the drivers and the cameras do. `hears`: the player's keys are for this now.
    /// `seen` is the car the cameras follow, `eyes` those of its driver.
    void update(blur::Cameras& cameras, float seconds, const Input::News& news, bool hears, const Settings& settings, const blur::Vehicle& seen,
                const std::optional<Vec3>& eyes, const std::optional<Session>& session);
    /// The race is over, or something went wrong: everything is as the game has it.
    void end(blur::Cameras* cameras);

    Place place() const { return m_place; }
    bool isOnFoot() const { return m_place == Place::Foot; }
    bool isInOwnCar() const { return m_place != Place::Foot && m_car == m_own; }
    /// He has got in or out in this picture, or was brought back.
    bool hasChanged() const { return m_changed; }

    Pose camera() const { return m_walker.camera(); }
    void setNearness(Nearness nearness) { m_walker.setNearness(nearness); }
    Nearness nearness() const { return m_walker.nearness(); }

    /// Where his eyes are in a car whose driver has his at `driver`, and whether that is the other side of it.
    Vec3 eyesFrom(const Vec3& driver) const { return m_place == Place::Seat ? onSeat(m_seat, driver) : driver; }
    bool isMirrored(const Vec3& driver) const { return m_place == Place::Seat && camera::isMirrored(m_seat, driver.x > 0); }

    /// Where his own car is while he isn't in it, and how far he, or the car he sits in, is turned to the right from the way it points: radians.
    struct Apart {
        Vec3 car;
        float turned;
    };
    std::optional<Apart> apart() const;

    /// Whose a car is. The name is that of another player.
    struct Owner {
        bool isSelf = false, isComputer = false;
        std::string name;
    };
    /// A car he could get into, when he stands beside one.
    struct Beside {
        std::uint32_t car;
        Owner owner;
        bool canDrive;
    };
    const std::optional<Beside>& beside() const { return m_beside; }
    bool hasComputers() const { return m_hasComputers; } ///< the race has cars that they drive, and those move on this PC
    bool canDrive() const { return m_canDrive; }         ///< the car he sits in
    const Owner& owner() const { return m_owner; }       ///< ... and whose it is
    /// He sits in his own car, and nobody or a computer drives it.
    bool canHaveChauffeur() const { return m_place == Place::Seat && m_car == m_own && !m_isDrivenByGuest; }
    bool hasChauffeur() const { return m_computerDrives; }
    float seconds() const { return m_seconds; } ///< since any of this has changed

    /// The figures of the drivers, and the one whose head is where the camera is, when it is in a car or in his eyes.
    Figures& figures() { return m_figures; }
    std::uint32_t seenFromInside() const { return m_inside; }
    unsigned hiddenOnFoot() const { return m_walker.hidden(); }

    /// This car stands still because somebody wants it to, and not because it is stuck. `car`: Vehicle::driver.
    bool isWaiting(std::uint32_t car) const;

    /// The game tells a car something. `message` may come back as another one, which is in `told` then.
    const blur::Message* onTellCar(const blur::Vehicle& vehicle, const blur::Message* message, blur::Controls& told);

    /// The other players of the race, and what the player here has to tell them: where he is, and how he drives a car that moves on another PC.
    Others& others() { return m_others; }
    std::optional<Report> report(bool lendsCar) const;
    std::optional<Steering> steering() const;
    std::uint8_t moverOf(std::uint8_t car) const; ///< the player whom his steering is for

private:
    /// A car of the race, in this picture. All of them, by their Vehicle::driver.
    struct InRace {
        std::uint32_t vehicle = 0; ///< its number here, see blur::vehicleOf()
        const blur::Vehicle* where = nullptr;
        std::uint8_t number = 0;   ///< ... and on every PC. Alone it is just its place
        bool movesHere = true;     ///< this PC works out how it moves
        bool isComputers = false;  ///< and not a player's
        std::uint8_t mover = 0;    ///< the player on whose PC it moves, when it is a computer's
        bool isGone = false;       ///< its player has left the game, and nobody sees it any more
    };

    bool meetRace(blur::Cameras& cameras);
    void meetCars(const std::optional<Session>& session);
    const blur::Vehicle* car() const { return blur::vehicleOf(m_car); }
    const InRace* known(const blur::Vehicle* vehicle) const;
    const InRace* carWith(std::uint8_t number) const;
    void walk(float seconds, const Input::News& news, bool hears, const Settings& settings);
    bool stopsFor(const Vec3& seen, float speed, bool isStopping) const;
    void getOut(const Vec3& eyes);
    void getIn(blur::Cameras& cameras, std::uint32_t car, bool drives);
    void takeSeat(Place place);
    Seat freeSeat(Seat first) const;
    void letComputerDrive(bool drives);
    void keepComputerDriving(float seconds);
    std::optional<std::uint32_t> findChauffeur() const;
    void lookForCars(bool carsStop);
    bool isTaken(const InRace& car) const;
    bool canDrive(const InRace& car) const;
    Owner ownerOf(const InRace& car) const;
    void showFigures(const blur::Vehicle& seen);

    std::uint32_t m_own = 0, m_car = 0; ///< the numbers of his car, and of the one he is in or was in last
    const blur::Vehicle* m_ownVehicle = nullptr;
    Place m_place = Place::Wheel;
    Seat m_seat = Seat::Front;
    bool m_changed = false, m_canDrive = true;
    Owner m_owner{.isSelf = true};
    std::uint32_t m_inside = 0;    ///< see seenFromInside()
    bool m_computerDrives = false; ///< his own car, while he rides along
    bool m_isDrivenByGuest = false; ///< ... another player does
    std::optional<std::uint32_t> m_chauffeur; ///< who sits at his wheel then
    float m_asked = 0;             ///< seconds since the computer was asked to
    float m_seconds = 0;

    Walker m_walker;
    Figures m_figures;
    Others m_others;
    std::vector<InRace> m_race;
    std::array<std::atomic<std::uint8_t>, Figures::kMost> m_numbers{}; ///< InRace::number, for the threads that move the cars
    std::vector<Car> m_cars;       ///< those close by
    bool m_carsDrive = false;      ///< one of them does
    bool m_hasComputers = false;
    std::optional<Beside> m_beside;
    std::atomic<std::uint32_t> m_stopping = 0; ///< a bit for each of the computer's cars that stops for somebody, see Vehicle::driver

    mutable std::mutex m_mutex;
    blur::Controls m_keys{}; ///< what the player last told his car
};

} // namespace camera
