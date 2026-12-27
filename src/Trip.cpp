#include "Trip.hpp"

#include "Log.hpp"
#include "game/Network.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>

namespace camera {
namespace {

constexpr float kStep = 1.0f / 30;   ///< seconds at most, on foot: a long picture is walked in several steps, so that no wall is missed
constexpr float kReach = 1.3f;       ///< metres from the side of a car
constexpr float kHalfWide = 0.95f, kHalfLong = 2.2f; ///< of a car, about
constexpr float kRoom = 0.55f;       ///< metres beside it, for somebody who gets out
constexpr float kClose = 14;         ///< metres: cars farther away can't do him anything
constexpr float kStands = 2;         ///< metres per second: slower than that, the brake would drive it back
constexpr float kSoftly = 0.45f;     ///< of its brakes, when nobody drives his car any more
constexpr float kBrakes = 11;        ///< metres per second, every second: a car needs so long to stop
constexpr float kGap = 6;            ///< metres that it leaves between them
constexpr float kWaits = 3;          ///< metres around it: while he is there it waits
constexpr float kAsksAgain = 1;      ///< seconds
constexpr float kNobodySees = 60;    ///< metres from him to the car whose driver he borrows
constexpr float kHopsOut = 9;        ///< metres per second at most that he still has when he gets out

Vec3 flat(const Vec3& v, const Vec3& otherwise) { return normalized({v.x, 0, v.z}, otherwise); }

Car carOf(const blur::Vehicle& vehicle)
{
    Car car;
    car.position = vehicle.position;
    car.axes = {vehicle.right, vehicle.up, vehicle.forward};
    if (vehicle.motion != nullptr)
        car.velocity = *reinterpret_cast<const Vec3*>(vehicle.motion + blur::kSpeedInMotion);
    return car;
}

/// Metres from the side of a car to a place, seen from the car.
float awayFrom(const Vec3& seen) { return std::hypot(std::max(std::abs(seen.x) - kHalfWide, 0.0f), std::max(std::abs(seen.z) - kHalfLong, 0.0f)); }

/// It stops, and then it waits with its handbrake on.
void stop(blur::Controls& told, const blur::Vehicle& vehicle, float brake)
{
    const float ahead = dot(carOf(vehicle).velocity, vehicle.forward);
    told.throttle = told.lean = 0;
    told.brake = ahead > kStands ? brake : 0.0f;
    told.handbrake = ahead < kStands;
    told.push = told.turn = {};
}

/// As the player's own keys, or as those of another player who is at its wheel.
void steer(blur::Controls& told, float throttle, float brake, float steering, float lean, bool handbrake)
{
    told.throttle = throttle;
    told.brake = brake;
    told.steering = steering;
    told.lean = lean;
    told.handbrake = handbrake;
    told.push = told.turn = {};
}

bool isDrivenBy(const blur::Vehicle& vehicle, int driver) { return vehicle.physics != nullptr && vehicle.physics->driver == driver; }

std::span<const blur::Race::Entry> carsOf(const blur::Race& race)
{
    return {race.cars, static_cast<std::size_t>(std::clamp(race.count, 0, static_cast<int>(std::size(race.cars))))};
}

} // namespace

Trip::Trip()
    : m_walker(
        [this](const Vec3& from, const Vec3& to) {
            Contact contact;
            contact.free = m_ownVehicle != nullptr ? std::clamp(blur::freeForBody(*m_ownVehicle, from, to, contact.normal), 0.0f, 1.0f) : 1.0f;
            return contact;
        },
        [this](const Vec3& from, const Vec3& to) { return m_ownVehicle != nullptr ? blur::freeBehindBody(*m_ownVehicle, from, to, !m_carsDrive) : 1.0f; })
{
}

/// Which car is his. Another one, or none: a new race, or the menus.
bool Trip::meetRace(blur::Cameras& cameras)
{
    const blur::Race* race = blur::race();
    const int index = race != nullptr && race->playerCount > 0 ? race->players[0].car : -1;
    const std::uint32_t own = index >= 0 && index < std::min<int>(race->count, static_cast<int>(std::size(race->cars))) ? race->cars[index].vehicle : 0;
    const blur::Vehicle* vehicle = own != 0 ? blur::vehicleOf(own) : nullptr;
    if (vehicle == nullptr || cameras.players == nullptr || cameras.playerCount < 1) {
        end(nullptr);
        return false;
    }
    if (own != m_own || vehicle != m_ownVehicle) {
        end(nullptr);
        m_own = m_car = own;
        m_ownVehicle = vehicle;
    }
    if (m_place != Place::Foot && car() == nullptr) // the car he was in is gone
        getIn(cameras, m_own, true);
    return true;
}

void Trip::end(blur::Cameras* cameras)
{
    if (m_place != Place::Wheel || m_car != m_own) {
        m_changed = true;
        if (m_computerDrives && m_ownVehicle != nullptr && blur::vehicleOf(m_own) == m_ownVehicle)
            blur::letComputerDrive(*m_ownVehicle, false);
        if (cameras != nullptr && cameras->players != nullptr && cameras->playerCount > 0 && m_own != 0)
            blur::follow(*cameras, m_own);
    }
    m_place = Place::Wheel;
    m_car = m_own;
    m_owner = {.isSelf = true};
    m_computerDrives = m_isDrivenByGuest = false;
    m_chauffeur.reset();
    m_beside.reset();
    m_stopping = 0;
    if (cameras != nullptr) {
        m_figures.begin();
        m_figures.finish();
    }
    else {
        m_ownVehicle = nullptr;
        m_own = m_car = 0;
        m_race.clear();
        m_others.forget();
        m_figures.forget();
    }
}

/// All cars of the race, and which of them are whose.
void Trip::meetCars(const std::optional<Session>& session)
{
    const blur::Grid* grid = session ? blur::grid() : nullptr;
    m_race.clear();
    std::uint32_t next = 0;
    for (const blur::Race::Entry& entry : carsOf(*blur::race())) {
        const std::uint32_t place = next++;
        const blur::Grid::Entry* inGrid = grid != nullptr && place < grid->count && place < std::size(grid->cars) ? &grid->cars[place] : nullptr;
        InRace car;
        car.vehicle = entry.vehicle;
        car.where = blur::vehicleOf(entry.vehicle);
        car.number = inGrid != nullptr ? inGrid->number : static_cast<std::uint8_t>(place);
        if (place < m_numbers.size())
            m_numbers[place] = car.number;
        if (car.where == nullptr)
            continue;
        const bool isOwn = car.where == m_ownVehicle;
        car.movesHere = !isDrivenBy(*car.where, blur::kOtherPc);
        car.isComputers = !isOwn && (car.movesHere ? !isDrivenBy(*car.where, blur::kPlayer) : inGrid != nullptr && inGrid->mover != 0);
        car.mover = !car.movesHere ? (inGrid != nullptr ? inGrid->mover : std::uint8_t{0}) : session ? session->own : static_cast<std::uint8_t>(m_ownVehicle->driver);
        car.isGone = !isOwn && !car.movesHere && !car.isComputers
                  && (!session || std::ranges::find(session->players, car.number, &Others::Known::number) == session->players.end());
        m_race.push_back(car);
    }
}

const Trip::InRace* Trip::known(const blur::Vehicle* vehicle) const
{
    const auto found = std::ranges::find(m_race, vehicle, &InRace::where);
    return vehicle != nullptr && found != m_race.end() ? &*found : nullptr;
}

const Trip::InRace* Trip::carWith(std::uint8_t number) const
{
    const auto found = std::ranges::find(m_race, number, &InRace::number);
    return found != m_race.end() ? &*found : nullptr;
}

/// Is a player at the wheel of a computer's car?
bool Trip::isTaken(const InRace& car) const
{
    return car.isComputers && ((m_place == Place::Wheel && m_car == car.vehicle) || m_others.guestAt(car.number) != nullptr);
}

/// His own car; or one with a computer driver, whose place he takes; or that of another player who has left it. Not that of somebody who plays on
/// the same PC.
bool Trip::canDrive(const InRace& car) const
{
    if (car.isGone)
        return false;
    const bool isPlayers = car.movesHere && !car.isComputers && car.where != m_ownVehicle;
    return !isPlayers && m_others.mayDrive(car.number, car.isComputers ? std::optional(car.mover) : std::nullopt);
}

Trip::Owner Trip::ownerOf(const InRace& car) const
{
    const Others::One* player = m_others.player(car.number);
    return {.isSelf = car.where == m_ownVehicle, .isComputer = car.isComputers, .name = player != nullptr ? player->name : ""};
}

void Trip::update(blur::Cameras& cameras, float seconds, const Input::News& news, bool hears, const Settings& settings, const blur::Vehicle& seen,
                  const std::optional<Vec3>& eyes, const std::optional<Session>& session)
{
    m_changed = false;
    if (!meetRace(cameras))
        return;
    m_seconds += seconds;
    meetCars(session);
    const InRace *own = known(m_ownVehicle), *sitsIn = known(car());
    m_others.update(seconds,
                    {.number = own != nullptr ? own->number : std::uint8_t{0},
                     .drives = m_place == Place::Wheel && sitsIn != nullptr ? std::optional(sitsIn->number) : std::nullopt},
                    session ? session->players : std::vector<Others::Known>());
    m_isDrivenByGuest = own != nullptr && m_others.guestAt(own->number) != nullptr;
    if (m_isDrivenByGuest)
        letComputerDrive(false);
    if (m_place != Place::Foot && sitsIn != nullptr && sitsIn->isGone)
        getIn(cameras, m_own, true);
    else if (m_place == Place::Wheel && sitsIn != nullptr && !canDrive(*sitsIn)) // its owner is back
        takeSeat(Place::Seat);
    lookForCars(settings.foot.carsStop);

    const Input::News::Foot& wants = news.foot;
    if (hears && wants.homes > 0 && !isInOwnCar())
        getIn(cameras, m_own, true);
    else if (hears && m_place == Place::Foot) {
        if (m_beside && !m_walker.isDown() && (wants.gets > 0 || wants.ridesAlong > 0))
            getIn(cameras, m_beside->car, wants.gets > 0 && m_beside->canDrive);
    }
    else if (hears) {
        if (wants.gets > 0)
            getOut(eyes.value_or(Vec3{-1, 0, 0}));
        else if (wants.ridesAlong > 0 && (m_place == Place::Wheel || m_canDrive))
            takeSeat(m_place == Place::Wheel ? Place::Seat : Place::Wheel);
        else if (wants.seats > 0 && m_place == Place::Seat)
            for (int i = 0; i < wants.seats; ++i)
                m_seat = freeSeat(static_cast<Seat>(static_cast<int>(m_seat) % 3 + 1)); // all but the wheel
        else if (wants.chauffeurs % 2 != 0 && canHaveChauffeur()) {
            letComputerDrive(!m_computerDrives);
            m_seconds = 0;
        }
    }

    if (m_place == Place::Foot) {
        walk(seconds, news, hears, settings);
        if (m_walker.isLost()) {
            info("On foot out of the world, so back into the car.");
            getIn(cameras, m_own, true);
        }
    }
    keepComputerDriving(seconds);
    showFigures(m_changed && car() != nullptr ? *car() : seen);
}

void Trip::walk(float seconds, const Input::News& news, bool hears, const Settings& settings)
{
    Walker::Wish wish;
    if (hears) {
        const Input::News::Foot& wants = news.foot;
        wish = {wants.right, wants.ahead, wants.sprints, wants.crouches, wants.jumps > 0, news.right, news.ahead, news.holds};
    }
    for (float left = seconds; left > 1e-4f; left -= kStep) {
        m_walker.update(std::min(left, kStep), wish, settings.foot, settings.mouse, m_cars);
        wish.lookRight = wish.lookUp = 0; // these come once
        wish.jumps = false;
    }
}

std::optional<Trip::Apart> Trip::apart() const
{
    const blur::Vehicle* sitsIn = m_place != Place::Foot ? car() : nullptr;
    if (m_ownVehicle == nullptr || isInOwnCar() || (m_place != Place::Foot && sitsIn == nullptr))
        return std::nullopt;
    const auto yawOf = [](const Vec3& ahead) { return std::atan2(ahead.x, ahead.z); };
    return Apart{m_ownVehicle->position, wrapped(yawOf(sitsIn != nullptr ? sitsIn->forward : m_walker.axes().forward) - yawOf(m_ownVehicle->forward))};
}

/// A computer's car stops when he stands in its way, and waits while he is beside it: otherwise nobody could ever get into one. `seen` is
/// where he is from there. Once it stops it goes on doing so, also when he takes a step aside.
bool Trip::stopsFor(const Vec3& seen, float speed, bool isStopping) const
{
    const float more = isStopping ? 1.3f : 1.0f, needs = kHalfLong + kGap + speed * speed / (2 * kBrakes);
    const bool isInTheWay = seen.z > 0 && seen.z < needs * more && std::abs(seen.x) < (2.3f + 0.05f * seen.z) * more;
    return std::abs(seen.y) < 4 && (isInTheWay || (speed < 2 * kStands && awayFrom(seen) < kWaits));
}

void Trip::lookForCars(bool carsStop)
{
    m_cars.clear();
    m_carsDrive = m_hasComputers = false;
    m_beside.reset();
    const InRace* sitsIn = m_place != Place::Foot ? known(car()) : nullptr;
    const bool couldDrive = std::exchange(m_canDrive, sitsIn != nullptr && canDrive(*sitsIn));
    if (m_place == Place::Seat && couldDrive != m_canDrive && !m_changed) // its owner has left the wheel, or is back
        m_seconds = 0;
    m_owner = sitsIn != nullptr ? ownerOf(*sitsIn) : Owner{};
    std::vector<Vec3> walkers; // the player himself is the last one
    for (const Others::One& one : m_others.all())
        if (one.isOnFoot())
            walkers.push_back(one.at);
    if (m_place == Place::Foot)
        walkers.push_back(m_walker.place());

    const std::uint32_t stopped = m_stopping.exchange(0);
    std::uint32_t stopping = 0;
    float nearest = kReach;
    for (const InRace& one : m_race) {
        const Car car = carOf(*one.where);
        const bool isComputersHere = one.isComputers && one.movesHere;
        m_hasComputers = m_hasComputers || isComputersHere;
        if (carsStop && isComputersHere && !isTaken(one) && one.where->driver < 32) {
            const std::uint32_t bit = 1u << one.where->driver;
            const float speed = std::max(dot(car.velocity, car.axes.forward), 0.0f);
            for (const Vec3& walker : walkers)
                if (stopsFor(car.axes.toLocal(walker - car.position), speed, (stopped & bit) != 0))
                    stopping |= bit;
        }
        if (m_place != Place::Foot || one.isGone || length(car.position - walkers.back()) > kClose)
            continue;
        m_cars.push_back(car);
        m_carsDrive = m_carsDrive || length(car.velocity) > kStands;
        const Vec3 seen = car.axes.toLocal(walkers.back() - car.position);
        if (const float away = awayFrom(seen); away < nearest && std::abs(seen.y) < 2.2f) {
            nearest = away;
            m_beside = {one.vehicle, ownerOf(one), canDrive(one)};
        }
    }
    m_stopping = stopping;
}

/// Beside his door; when something is there, on the other side, behind the car or in front of it. `eyes`: the driver's.
void Trip::getOut(const Vec3& eyes)
{
    const blur::Vehicle* from = car();
    if (from == nullptr)
        return;
    const Car car = carOf(*from);
    const Vec3 forward = flat(car.axes.forward, {0, 0, 1}), right = cross(kUp, forward), middle = car.position + kUp * 0.4f;
    const Vec3 his = eyesFrom(eyes), beside = right * (kHalfWide + kRoom);
    const Vec3 toDoor = beside * (his.x > 0 ? 1.0f : -1.0f), back = forward * -(kHalfLong + kRoom + 0.2f);
    Vec3 place = middle + back;
    for (const Vec3& way : {toDoor, toDoor * -1, back, back * -1})
        if (Vec3 wall; blur::freeForBody(*from, middle, middle + way * 1.2f, wall, from->body) >= 1) {
            place = middle + way;
            break;
        }

    letComputerDrive(false);
    m_place = Place::Foot;
    m_changed = true;
    m_seconds = 0;
    const float speed = length(car.velocity);
    m_walker.begin(place - kUp * 0.7f, forward, speed > kStands ? car.velocity * (std::min(speed, kHopsOut) / speed) : Vec3{}); // the game's cameras stay with the car
}

void Trip::getIn(blur::Cameras& cameras, std::uint32_t number, bool drives)
{
    if (number != m_car || m_place == Place::Foot) {
        m_car = number;
        blur::follow(cameras, number);
    }
    m_beside.reset();
    takeSeat(drives ? Place::Wheel : Place::Seat);
}

/// Whoever only rides along in his own car sits in one that stands still, until he calls somebody who drives.
void Trip::takeSeat(Place place)
{
    letComputerDrive(false);
    m_place = place;
    m_seat = freeSeat(Seat::Front);
    m_changed = true;
    m_seconds = 0;
}

/// The next one, from `first` on, where nobody sits; there are three besides the wheel. `first`, when all are taken.
Seat Trip::freeSeat(Seat first) const
{
    const InRace* in = known(car());
    if (in == nullptr)
        return first;
    const bool hasMovedOver = in->isComputers && m_others.guestAt(in->number) != nullptr; // its driver
    for (int i = 0; i < 3; ++i) {
        const auto seat = static_cast<Seat>((static_cast<int>(first) - 1 + i) % 3 + 1);
        const bool isFree = std::ranges::none_of(m_others.all(), [&](const Others::One& one) { return one.isIn(in->number) && m_others.seatOf(one) == seat; });
        if (isFree && !(hasMovedOver && seat == Seat::Front))
            return seat;
    }
    return first;
}

void Trip::letComputerDrive(bool drives)
{
    if (drives == m_computerDrives)
        return;
    m_computerDrives = drives;
    m_chauffeur = drives ? findChauffeur() : std::nullopt;
    m_asked = 0;
    if (m_ownVehicle != nullptr)
        blur::letComputerDrive(*m_ownVehicle, drives);
}

/// When the game puts his car back on the track, it gives him the wheel again.
void Trip::keepComputerDriving(float seconds)
{
    m_asked += seconds;
    if (!m_computerDrives || m_asked < kAsksAgain || !isDrivenBy(*m_ownVehicle, blur::kPlayer))
        return;
    blur::letComputerDrive(*m_ownVehicle, true);
    m_asked = 0;
}

/// The computers' driver of any car that is so far away that nobody sees that he is missing there. Nobody, when there are none: then the car
/// drives by itself.
std::optional<std::uint32_t> Trip::findChauffeur() const
{
    std::vector<std::uint32_t> all, far_;
    for (const InRace& one : m_race) {
        const blur::Driver* driver = one.isComputers ? blur::driverAt(one.where->driver) : nullptr;
        const blur::Skin* skin = driver != nullptr ? blur::skinOf(*driver) : nullptr;
        if (skin == nullptr || skin->count != blur::kDriverBones)
            continue;
        all.push_back(one.where->driver);
        if (length(one.where->position - m_ownVehicle->position) > kNobodySees)
            far_.push_back(one.where->driver);
    }
    const std::vector<std::uint32_t>& those = far_.empty() ? all : far_;
    return those.empty() ? std::nullopt : std::optional(those[GetTickCount() / 7 % those.size()]);
}

void Trip::showFigures(const blur::Vehicle& seen)
{
    const blur::Vehicle* there = car();
    const std::uint32_t self = m_ownVehicle->driver;
    const bool isElsewhere = there != nullptr && there != m_ownVehicle && m_place != Place::Foot;
    const bool watchesOther = m_place == Place::Wheel && !isElsewhere && &seen != m_ownVehicle; // the game does that at times
    m_inside = watchesOther ? seen.driver : self;
    m_figures.begin();
    m_figures.watch(m_inside);
    if (m_place == Place::Foot)
        m_figures.stand(self, m_walker.place(), m_walker.axes(), bonesOf(m_walker.posture()));
    else if (there != nullptr && (isElsewhere || m_place == Place::Seat))
        m_figures.sit(self, *there, m_place == Place::Seat ? m_seat : Seat::Wheel);

    for (const Others::One& one : m_others.all()) {
        if (one.isOnFoot())
            m_figures.stand(one.car, one.at, looking(one.yaw, 0), bonesOf(moving(one.movement)));
        else if (const InRace* in = one.isOut() ? carWith(one.said.car) : nullptr; in != nullptr)
            m_figures.sit(one.car, *in->where, m_others.seatOf(one));
    }
    for (const InRace& one : m_race)
        if (isTaken(one)) // its driver has moved over
            m_figures.sit(one.where->driver, *one.where, Seat::Front);
    if (m_computerDrives && m_chauffeur)
        m_figures.sit(*m_chauffeur, *m_ownVehicle, Seat::Wheel);
    m_figures.finish();
}

bool Trip::isWaiting(std::uint32_t number) const
{
    if (number < 32 && (m_stopping & 1u << number) != 0)
        return true;
    const blur::Vehicle* drives = m_place == Place::Wheel && m_car != m_own ? car() : nullptr;
    if (drives != nullptr && drives->driver == number)
        return true;
    const bool isOwn = m_ownVehicle != nullptr && m_ownVehicle->driver == number; // that one gets help, whoever drives it
    return !isOwn && number < m_numbers.size() && m_others.wheelOf(m_numbers[number]).isTaken;
}

const blur::Message* Trip::onTellCar(const blur::Vehicle& vehicle, const blur::Message* message, blur::Controls& told)
{
    const bool isOwn = &vehicle == m_ownVehicle, isPlayers = message->kind == blur::kPlayerSteers;
    if ((!isPlayers && message->kind != blur::kComputerSteers) || (isPlayers && !isOwn))
        return message;
    const auto& says = *static_cast<const blur::Controls*>(message);
    blur::Controls keys;
    {
        const std::lock_guard lock(m_mutex);
        if (isPlayers)
            m_keys = says;
        keys = m_keys;
    }
    told = says;
    if (m_place == Place::Wheel && (isOwn ? m_car == m_own : &vehicle == car())) {
        if (isOwn)
            return message;
        steer(told, keys.throttle, keys.brake, keys.steering, keys.lean, keys.handbrake);
        return &told;
    }
    if (const Others::Wheel wheel = vehicle.driver < m_numbers.size() ? m_others.wheelOf(m_numbers[vehicle.driver]) : Others::Wheel{}; wheel.isTaken) {
        if (wheel.steering)
            steer(told, wheel.steering->throttle, wheel.steering->brake, wheel.steering->steering, wheel.steering->lean, wheel.steering->handbrake);
        else
            stop(told, vehicle, kSoftly);
        return &told;
    }
    if (isPlayers) { // nobody is at the wheel of his car
        told.steering = 0;
        stop(told, vehicle, kSoftly);
        return &told;
    }
    if (vehicle.driver < 32 && (m_stopping & 1u << vehicle.driver) != 0) {
        stop(told, vehicle, 1);
        return &told;
    }
    return message;
}

std::optional<Report> Trip::report(bool lendsCar) const
{
    const InRace* in = m_ownVehicle != nullptr ? known(car()) : nullptr;
    if (in == nullptr && m_ownVehicle != nullptr)
        in = known(m_ownVehicle);
    if (in == nullptr)
        return std::nullopt;
    Report report{.place = m_place, .seat = m_place == Place::Seat ? m_seat : Seat::Wheel, .car = in->number, .lends = lendsCar};
    if (m_place == Place::Foot) {
        report.at = m_walker.place();
        report.velocity = m_walker.velocity();
        report.yaw = m_walker.yaw();
        report.steps = m_walker.steps();
        report.movement = m_walker.movement();
    }
    return report;
}

std::uint8_t Trip::moverOf(std::uint8_t number) const
{
    const InRace* one = carWith(number);
    return one != nullptr && one->isComputers ? one->mover : number;
}

std::optional<Steering> Trip::steering() const
{
    const InRace* in = m_place == Place::Wheel && m_car != m_own ? known(car()) : nullptr;
    if (in == nullptr || in->movesHere)
        return std::nullopt;
    const std::lock_guard lock(m_mutex);
    return Steering{in->number, m_keys.handbrake, std::clamp(m_keys.throttle, 0.0f, 1.0f), std::clamp(m_keys.brake, 0.0f, 1.0f), std::clamp(m_keys.steering, -1.0f, 1.0f),
                    std::clamp(m_keys.lean, -1.0f, 1.0f)};
}

} // namespace camera
