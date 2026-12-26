#include "Trip.hpp"

#include "Log.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <span>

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
    m_computerDrives = m_watchesOther = false;
    m_chauffeur.reset();
    m_beside.reset();
    m_stopping = 0;
    if (cameras != nullptr) {
        m_figures.begin({});
        m_figures.finish();
    }
    else {
        m_ownVehicle = nullptr;
        m_own = m_car = 0;
        m_figures.forget();
    }
}

/// His own car; or one with a computer driver, whose place he takes.
bool Trip::canDrive(std::uint32_t number, const blur::Vehicle& vehicle) const { return number == m_own || isDrivenBy(vehicle, blur::kComputer); }

void Trip::update(blur::Cameras& cameras, float seconds, const Input::News& news, bool hears, const Settings& settings, const blur::Vehicle& seen,
                  const std::optional<Vec3>& eyes)
{
    m_changed = false;
    if (!meetRace(cameras))
        return;
    m_seconds += seconds;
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
            m_seat = static_cast<Seat>((static_cast<int>(m_seat) - 1 + wants.seats) % 3 + 1); // all but the wheel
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
    m_isAlone = true;
    m_beside.reset();
    const blur::Vehicle* sitsIn = m_place != Place::Foot ? car() : nullptr;
    m_canDrive = sitsIn != nullptr && canDrive(m_car, *sitsIn);
    const std::uint32_t stopped = m_stopping.exchange(0);
    std::uint32_t stopping = 0;
    const Vec3 at = m_walker.place();
    float nearest = kReach;
    for (const blur::Race::Entry& entry : carsOf(*blur::race())) {
        const std::uint32_t number = entry.vehicle;
        const blur::Vehicle* vehicle = blur::vehicleOf(number);
        if (vehicle == nullptr)
            continue;
        m_isAlone = m_isAlone && !isDrivenBy(*vehicle, blur::kOtherPc);
        const bool isComputers = number != m_own && isDrivenBy(*vehicle, blur::kComputer);
        m_hasComputers = m_hasComputers || isComputers;
        if (m_place != Place::Foot)
            continue;
        const Car car = carOf(*vehicle);
        const Vec3 seen = car.axes.toLocal(at - car.position);
        const std::uint32_t bit = vehicle->driver < 32 ? 1u << vehicle->driver : 0;
        if (carsStop && isComputers && stopsFor(seen, std::max(dot(car.velocity, car.axes.forward), 0.0f), (stopped & bit) != 0))
            stopping |= bit;
        if (length(car.position - at) > kClose)
            continue;
        m_cars.push_back(car);
        m_carsDrive = m_carsDrive || length(car.velocity) > kStands;
        if (const float away = awayFrom(seen); away < nearest && std::abs(seen.y) < 2.2f) {
            nearest = away;
            m_beside = {number, number == m_own, canDrive(number, *vehicle)};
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
    m_seat = Seat::Front;
    m_changed = true;
    m_seconds = 0;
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

/// Any driver of this race, whose car is so far away that nobody sees that he is missing there. Nobody, when there are no others.
std::optional<std::uint32_t> Trip::findChauffeur() const
{
    std::vector<std::uint32_t> all, far_;
    for (const blur::Race::Entry& entry : carsOf(*blur::race())) {
        const blur::Vehicle* vehicle = blur::vehicleOf(entry.vehicle);
        const blur::Driver* driver = vehicle != nullptr && entry.vehicle != m_own ? blur::driverAt(vehicle->driver) : nullptr;
        const blur::Skin* skin = driver != nullptr ? blur::skinOf(*driver) : nullptr;
        if (skin == nullptr || skin->count != blur::kDriverBones)
            continue;
        all.push_back(vehicle->driver);
        if (length(vehicle->position - m_ownVehicle->position) > kNobodySees)
            far_.push_back(vehicle->driver);
    }
    const std::vector<std::uint32_t>& those = far_.empty() ? all : far_;
    return those.empty() ? std::nullopt : std::optional(those[GetTickCount() / 7 % those.size()]);
}

void Trip::showFigures(const blur::Vehicle& seen)
{
    const blur::Vehicle* there = car();
    const bool isElsewhere = there != nullptr && there != m_ownVehicle && m_place != Place::Foot;
    m_watchesOther = m_place == Place::Wheel && !isElsewhere && &seen != m_ownVehicle;
    const blur::Vehicle* host = isElsewhere ? there : m_watchesOther ? &seen : nullptr;
    m_figures.begin({m_ownVehicle->driver, host != nullptr ? std::optional(host->driver) : std::nullopt, m_chauffeur});
    if (m_place == Place::Foot)
        m_figures.stand(Figures::kPlayer, m_walker.place(), m_walker.axes(), bonesOf(m_walker.posture()));
    else if (there != nullptr && m_place == Place::Seat)
        m_figures.sit(Figures::kPlayer, *there, m_seat);
    else if (isElsewhere) { // he has taken the wheel, so its driver has moved over
        m_figures.sit(Figures::kPlayer, *there, Seat::Wheel);
        m_figures.sit(Figures::kHost, *there, Seat::Front);
    }
    if (m_computerDrives && m_chauffeur)
        m_figures.sit(Figures::kChauffeur, *m_ownVehicle, Seat::Wheel);
    m_figures.finish();
}

bool Trip::isWaiting(std::uint32_t number) const
{
    if (number < 32 && (m_stopping & 1u << number) != 0)
        return true;
    const blur::Vehicle* drives = m_place == Place::Wheel && m_car != m_own ? car() : nullptr;
    return drives != nullptr && drives->driver == number;
}

const blur::Message* Trip::onTellCar(const blur::Vehicle& vehicle, const blur::Message* message, blur::Controls& told)
{
    if (message->kind == blur::kPlayerSteers && &vehicle == m_ownVehicle) {
        m_keys = *static_cast<const blur::Controls*>(message);
        if (m_place == Place::Wheel && m_car == m_own)
            return message;
        told = m_keys;
        told.steering = 0;
        stop(told, vehicle, kSoftly);
        return &told;
    }
    if (message->kind != blur::kComputerSteers)
        return message;
    if (vehicle.driver < 32 && (m_stopping & 1u << vehicle.driver) != 0) {
        told = *static_cast<const blur::Controls*>(message);
        stop(told, vehicle, 1);
        return &told;
    }
    if (m_place == Place::Wheel && m_car != m_own && &vehicle == car()) {
        told = *static_cast<const blur::Controls*>(message);
        told.throttle = m_keys.throttle;
        told.brake = m_keys.brake;
        told.steering = m_keys.steering;
        told.lean = m_keys.lean;
        told.handbrake = m_keys.handbrake;
        told.push = told.turn = {};
        return &told;
    }
    return message;
}

} // namespace camera
