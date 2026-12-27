#include "Figures.hpp"

#include <algorithm>
#include <cstring>

namespace camera {
namespace {

constexpr float kRearSeats = 0.82f; ///< metres behind the front ones

bool isRear(Seat seat) { return seat == Seat::RearRight || seat == Seat::RearLeft; }

} // namespace

bool isMirrored(Seat seat, bool driverIsRight) { return seat == Seat::Front || (isRear(seat) && (seat == Seat::RearRight) != driverIsRight); }

Vec3 onSeat(Seat seat, const Vec3& driver)
{
    return {isMirrored(seat, driver.x > 0) ? -driver.x : driver.x, driver.y, driver.z - (isRear(seat) ? kRearSeats : 0)};
}

void Figures::begin()
{
    const std::lock_guard lock(m_mutex);
    for (std::uint32_t who = 0; who < kMost; ++who) {
        Actor& actor = m_actors[who];
        blur::Driver* const driver = blur::driverAt(who);
        if (driver != actor.driver) { // another race
            actor.driver = driver;
            actor.car = nullptr;
            actor.asDriver.reset();
            actor.hidden = 0;
        }
        if (driver != nullptr && driver->car != &actor.stand)
            actor.car = driver->car;
        actor.matters = actor.isAway = false;
        actor.posture.reset();
    }
}

void Figures::stand(std::uint32_t who, const Vec3& place, const Axes& axes, const Bones& bones)
{
    const std::lock_guard lock(m_mutex);
    if (who >= kMost || m_actors[who].driver == nullptr || m_actors[who].car == nullptr)
        return;
    Actor& actor = m_actors[who];
    std::memcpy(&actor.stand, actor.car, sizeof(actor.stand));
    actor.stand.right = axes.right;
    actor.stand.up = axes.up;
    actor.stand.forward = axes.forward;
    actor.stand.position = place - axes.toWorld(actor.driver->seat);
    actor.stand.velocity = actor.stand.acceleration = {};
    actor.posture = bones;
    actor.matters = actor.isAway = true;
}

void Figures::sit(std::uint32_t who, const blur::Vehicle& car, Seat seat)
{
    const std::lock_guard lock(m_mutex);
    if (who >= kMost || car.driver >= kMost)
        return;
    Actor &actor = m_actors[who], &host = m_actors[car.driver];
    if (actor.driver == nullptr || actor.car == nullptr || host.driver == nullptr || host.car == nullptr)
        return;
    const blur::Drawn& drawn = *host.car;
    const Axes axes{drawn.right, drawn.up, drawn.forward};
    std::memcpy(&actor.stand, &drawn, sizeof(actor.stand));
    actor.stand.position = drawn.position + axes.toWorld(host.driver->seat - actor.driver->seat);
    host.driver->mayRest = false; // he shows how one sits there, also when he is out of the picture himself
    host.matters = true;
    actor.host = car.driver;
    actor.seat = seat;
    actor.matters = actor.isAway = true;
}

void Figures::watch(std::uint32_t who)
{
    const std::lock_guard lock(m_mutex);
    if (who < kMost)
        m_actors[who].matters = true;
}

void Figures::finish()
{
    const std::lock_guard lock(m_mutex);
    for (std::uint32_t who = 0; who < kMost; ++who) {
        Actor& actor = m_actors[who];
        m_skins[who] = actor.driver != nullptr && actor.matters ? blur::skinOf(*actor.driver) : nullptr;
        if (actor.isAway) {
            actor.driver->car = &actor.stand;
            actor.driver->mayRest = false; // his own car may be out of the picture, or see-through
            if (actor.driver->drawable != nullptr)
                blur::show(*actor.driver->drawable);
        }
        else
            comeBack(actor);
    }
}

/// Back to the place that the game has for him.
void Figures::comeBack(Actor& actor)
{
    actor.isAway = false;
    if (actor.driver != nullptr && actor.car != nullptr && actor.driver->car == &actor.stand)
        actor.driver->car = actor.car;
}

void Figures::forget()
{
    const std::lock_guard lock(m_mutex);
    std::ranges::fill(m_skins, nullptr);
    for (Actor& actor : m_actors) {
        actor.driver = nullptr;
        actor.car = nullptr;
        actor.matters = actor.isAway = false;
        actor.asDriver.reset();
        actor.hidden = 0;
    }
}

/// Nothing of him is there when all goes to one point. That is so on the rear seats, because not every car has them.
Bones Figures::bonesOf(const Actor& actor) const
{
    if (!actor.isAway)
        return *actor.asDriver;
    if (actor.posture)
        return *actor.posture;
    const std::optional<Bones>& driver = m_actors[actor.host].asDriver;
    if (!driver || isRear(actor.seat))
        return {};
    if (actor.seat == Seat::Wheel)
        return *driver;
    return asPassenger(*driver, true);
}

void Figures::dress(const Actor& actor, const blur::Skin& skin) const
{
    std::ranges::copy(bonesOf(actor), skin.bones);
    if (actor.hidden != 0)
        blur::hide(skin, actor.hidden);
}

void Figures::onSkin(const blur::Skin& skin)
{
    const auto found = std::ranges::find_if(m_skins, [&skin](const auto& one) { return one == &skin; });
    if (found == m_skins.end() || skin.count != blur::kDriverBones || skin.bones == nullptr)
        return;
    const std::lock_guard lock(m_mutex);
    Actor& actor = m_actors[static_cast<std::size_t>(found - m_skins.begin())];
    std::copy_n(skin.bones, blur::kDriverBones, actor.asDriver.emplace().begin());
    if (actor.isAway || actor.hidden != 0)
        dress(actor, skin);
}

/// The game moves nobody while the race stands still, so the skins as they are now change at once.
void Figures::hide(std::uint32_t who, unsigned parts)
{
    const std::lock_guard lock(m_mutex);
    for (std::uint32_t i = 0; i < kMost; ++i) {
        Actor& actor = m_actors[i];
        const unsigned hidden = i == who ? parts : 0;
        if (actor.hidden == hidden)
            continue;
        actor.hidden = hidden;
        const blur::Skin* skin = m_skins[i];
        if (skin != nullptr && actor.asDriver && skin->count == blur::kDriverBones && skin->bones != nullptr)
            dress(actor, *skin);
    }
}

} // namespace camera
