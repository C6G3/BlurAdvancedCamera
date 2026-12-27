#include "Walker.hpp"

#include <algorithm>
#include <cmath>

namespace camera {
namespace {

constexpr float kGravity = 9.81f, kJump = 3.4f;  ///< metres per second: 0.6 m high
constexpr float kRadius = 0.3f;                  ///< so much room his body needs
constexpr float kStepUp = 0.45f, kStepDown = 0.4f;
constexpr float kSteepest = 0.6f;                ///< of the ground: how much of its normal has to point up
constexpr float kCarWide = 0.95f, kCarLong = 2.25f, kCarHigh = 1.3f; ///< half of it, half of it, and above its middle
constexpr float kDrives = 2.5f;                  ///< metres per second: from then on a car pushes him away
constexpr float kThrows = 5;                     ///< ... and from then on he falls
constexpr float kTips = 0.35f, kLies = 0.9f, kGetsUp = 1.1f; ///< seconds: that long he falls, lies and gets up
constexpr float kTooClose = 0.5f;                ///< metres from his head to the camera

struct Behind {
    float distance, aside, high;
};
constexpr Behind kClose{2.6f, 0.22f, 0.05f}, kFar{4.8f, 0, 0.35f};
constexpr Vec3 kEyes{0, 0.085f, 0.10f};          ///< from where his head turns, seen the way he looks
constexpr float kLowest = -55 * kRadians, kHighest = 70 * kRadians;
constexpr float kLowestFromEyes = -78 * kRadians, kHighestFromEyes = 80 * kRadians;
constexpr float kFieldOfView = 58 * kRadians, kFromEyes = 64 * kRadians;
constexpr float kHeadTurns = 50 * kRadians;      ///< without his feet

float approach(float value, float aim, float most) { return value + std::clamp(aim - value, -most, most); }

} // namespace

Nearness nearnessOf(View view) { return view == View::Interior ? Nearness::Eyes : view == View::Far ? Nearness::Far : Nearness::Close; }

std::vector<Nearness> nearnessesIn(const std::vector<View>& order)
{
    std::vector<Nearness> all;
    const auto add = [&all](Nearness one) {
        if (std::ranges::find(all, one) == all.end())
            all.push_back(one);
    };
    for (const View view : order)
        add(nearnessOf(view));
    for (const Nearness one : {Nearness::Eyes, Nearness::Far, Nearness::Close}) // what he has left out in his car he may still want here
        add(one);
    return all;
}

Nearness nextOf(Nearness now, const std::vector<View>& order)
{
    const std::vector<Nearness> all = nearnessesIn(order);
    return all[static_cast<std::size_t>(std::ranges::find(all, now) - all.begin() + 1) % all.size()];
}

void Walker::begin(const Vec3& place, const Vec3& forward, const Vec3& velocity)
{
    m_place = place;
    m_velocity = velocity;
    m_yaw = m_viewYaw = m_softYaw = std::atan2(forward.x, forward.z);
    m_viewPitch = m_softPitch = -8 * kRadians;
    m_isOnGround = true;
    m_falling = 0;
    m_movement = {};
    m_isThrown = false;
    if (length(velocity) > kThrows)
        throwDown(normalized(velocity, forward));
    m_free = 1;
    m_still = 10;
    stand(0, false);
    m_softY = m_place.y;
    film(100);
}

void Walker::update(float seconds, const Wish& asked, const Settings::Foot& foot, const Settings::Mouse& mouse, std::span<const Car> cars)
{
    Wish wish = asked;
    if (isDown()) { // he can only look around
        wish.right = wish.ahead = 0;
        wish.crouches = wish.jumps = false;
    }
    look(seconds, wish, mouse);
    walk(seconds, wish, foot);
    pushAway(cars);
    stand(seconds, wish.jumps);
    lie(seconds);
    film(seconds);
}

void Walker::walk(float seconds, const Wish& wish, const Settings::Foot& foot)
{
    const Axes view = looking(m_viewYaw, 0);
    Vec3 way = view.right * wish.right + view.forward * wish.ahead;
    const float size = std::min(length(way), 1.0f);
    way = normalized(way, {});
    const float wanted = size * (wish.crouches ? foot.crouch : wish.sprints ? foot.sprint : foot.walk);
    Vec3 flat{m_velocity.x, 0, m_velocity.z};
    const Vec3 change = way * wanted - flat;
    const float grip = !m_isOnGround ? 2.5f : isDown() ? 9.0f : wanted > length(flat) ? 12.0f : 18.0f;
    flat = flat + normalized(change, {}) * std::min(length(change), grip * seconds);

    // He turns where he goes. When one looks out of his eyes he goes on looking there, also when he steps aside or backwards; and standing he
    // first turns only his head.
    const bool fromEyes = m_nearness == Nearness::Eyes && !isDown(), goes = size > 0.05f;
    const float off = wrapped((fromEyes ? m_viewYaw : std::atan2(way.x, way.z)) - m_yaw);
    if (goes || (fromEyes && std::abs(off) > kHeadTurns)) {
        const float turn = (goes ? off : off - std::copysign(kHeadTurns, off)) * follow(seconds, 0.10f);
        m_yaw = wrapped(m_yaw + turn);
        m_movement.turning += (turn / std::max(seconds, 1e-3f) - m_movement.turning) * follow(seconds, 0.12f);
    }
    else
        m_movement.turning -= m_movement.turning * follow(seconds, 0.12f);

    const Vec3 moved = slide(flat * seconds);
    m_place = m_place + moved;
    keepAway();
    if (seconds > 0) { // a wall takes the speed that goes into it
        const Vec3 now = moved * (1 / seconds);
        flat = length(now) < length(flat) ? now : flat;
    }
    m_velocity = {flat.x, m_velocity.y, flat.z};

    const float speed = length(flat);
    m_movement.time += seconds;
    m_movement.speed = isDown() ? 0 : speed;
    m_movement.crouch = approach(m_movement.crouch, wish.crouches ? 1.0f : 0.0f, seconds / 0.22f);
    const float steps = dot(way, axes().forward) < -0.3f ? -1.0f : 1.0f; // backwards
    m_steps = m_movement.speed > 0.05f ? steps * stepsPerSecond(speed, m_movement.crouch) : 0;
    m_movement.phase += m_steps * seconds;
    m_movement.phase -= std::floor(m_movement.phase);
}

/// How far he gets on this way. Along a wall he goes on.
Vec3 Walker::slide(Vec3 way) const
{
    Vec3 done;
    for (int turn = 0; turn < 3 && length(way) > 1e-4f; ++turn) {
        const Vec3 direction = normalized(way, {});
        const float distance = length(way) + kRadius;
        Contact nearest;
        for (const float high : {kStepUp + 0.02f, 1.0f, 1.55f}) {
            if (high > 1.2f && m_movement.crouch > 0.5f)
                continue;
            const Vec3 from = m_place + done + kUp * high;
            if (const Contact contact = m_solid(from, from + direction * distance); contact.free < nearest.free)
                nearest = contact;
        }
        const float room = nearest.free * distance - kRadius;
        if (nearest.free >= 1 || room >= length(way))
            return done + way;
        const Vec3 step = direction * std::max(room - 0.005f, -0.05f);
        done = done + step;
        const Vec3 normal = normalized({nearest.normal.x, 0, nearest.normal.z}, direction * -1);
        way = way - step;
        way = way - normal * std::min(dot(way, normal), 0.0f);
    }
    return done;
}

/// Whatever has come closer than his body needs, from any side, pushes him back.
void Walker::keepAway()
{
    constexpr int kDirections = 8;
    for (int turn = 0; turn < 2; ++turn) {
        Vec3 push;
        for (const float high : {kStepUp + 0.02f, 1.1f}) {
            if (high > 1 && m_movement.crouch > 0.5f)
                continue;
            const Vec3 from = m_place + kUp * high;
            for (int i = 0; i < kDirections; ++i) {
                const Vec3 direction = looking(2 * kPi * static_cast<float>(i) / kDirections, 0).forward;
                const float missing = (1 - m_solid(from, from + direction * kRadius).free) * kRadius;
                if (missing > length(push) + 0.002f)
                    push = direction * -missing;
            }
        }
        if (length(push) == 0)
            return;
        m_place = m_place + push;
    }
}

/// Who stands in the way of a car that drives is thrown aside.
void Walker::pushAway(std::span<const Car> cars)
{
    for (const Car& car : cars) {
        const float speed = length(car.velocity);
        if (speed < kDrives)
            continue;
        const Vec3 seen = car.axes.toLocal(m_place - car.position);
        if (std::abs(seen.x) > kCarWide + kRadius || std::abs(seen.z) > kCarLong + kRadius || seen.y > kCarHigh || seen.y < -2)
            continue;
        const float side = seen.x < 0 ? -1.0f : 1.0f;
        m_place = m_place + car.axes.right * (side * (kCarWide + kRadius + 0.05f) - seen.x);
        m_velocity = car.velocity * 0.45f + car.axes.right * (side * (2 + 0.08f * speed));
        m_velocity.y = std::min(5.0f, 1.5f + 0.12f * speed);
        m_isOnGround = false;
        if (speed > kThrows)
            throwDown(normalized({m_velocity.x, 0, m_velocity.z}, axes().forward * -1));
    }
}

/// He falls to that side, on his back or on his face.
void Walker::throwDown(const Vec3& way)
{
    m_isThrown = true;
    m_lies = 0;
    m_movement.onFace = dot(way, axes().forward) > 0;
    m_fallsYaw = m_movement.onFace ? std::atan2(way.x, way.z) : std::atan2(-way.x, -way.z);
}

/// Thrown down, he lies there for a moment once he has come to rest. Then he gets up.
void Walker::lie(float seconds)
{
    if (m_isThrown && m_isOnGround && std::hypot(m_velocity.x, m_velocity.z) < 0.5f)
        m_isThrown = (m_lies += seconds) < kLies;
    if (m_isThrown && m_lies == 0)
        m_yaw = wrapped(m_yaw + wrapped(m_fallsYaw - m_yaw) * follow(seconds, 0.12f));
    m_movement.down = approach(m_movement.down, m_isThrown ? 1.0f : 0.0f, seconds / (m_isThrown ? kTips : kGetsUp));
}

void Walker::stand(float seconds, bool jumps)
{
    const bool wasOnGround = m_isOnGround;
    if (m_isOnGround && jumps && m_movement.crouch < 0.5f) {
        m_velocity.y = kJump;
        m_isOnGround = false;
    }
    if (!m_isOnGround) {
        m_velocity.y -= kGravity * seconds;
        if (m_velocity.y > 0) // his head
            if (const Vec3 from = m_place + kUp; m_solid(from, from + kUp * (0.75f + m_velocity.y * seconds)).free < 1)
                m_velocity.y = 0;
    }
    const float down = m_isOnGround ? kStepDown : std::max(0.0f, -m_velocity.y * seconds), above = 0.9f;
    const Vec3 from = m_place + kUp * above;
    const Contact ground = m_solid(from, from - kUp * (above + down + 0.02f));
    const float high = from.y - ground.free * (above + down + 0.02f);
    const bool isGround = ground.free < 1 && ground.normal.y > kSteepest;
    if (isGround && (m_isOnGround || m_velocity.y <= 0) && (m_isOnGround || m_place.y + m_velocity.y * seconds <= high)) {
        if (!wasOnGround)
            m_movement.dip = std::clamp(-m_velocity.y * 0.035f, 0.0f, 0.3f);
        m_place.y = high;
        m_velocity.y = 0;
        m_isOnGround = true;
        m_falling = 0;
    }
    else {
        m_isOnGround = false;
        m_place.y += m_velocity.y * seconds;
        m_falling += seconds;
    }
    m_movement.dip -= m_movement.dip * follow(seconds, 0.16f);
    m_movement.air = approach(m_movement.air, m_falling > 0.08f ? 1.0f : 0.0f, seconds / 0.18f);
    m_softY = m_isOnGround ? m_softY + (m_place.y - m_softY) * follow(seconds, 0.09f) : m_place.y;
}

void Walker::look(float seconds, const Wish& wish, const Settings::Mouse& mouse)
{
    const float step = kMouseStep * mouse.sensitivity;
    m_viewYaw = wrapped(m_viewYaw + wish.lookRight * step);
    const bool fromEyes = m_nearness == Nearness::Eyes;
    m_viewPitch = std::clamp(m_viewPitch + (mouse.invertY ? -wish.lookUp : wish.lookUp) * step, fromEyes ? kLowestFromEyes : kLowest,
                             fromEyes ? kHighestFromEyes : kHighest);
    m_still = wish.holds || wish.lookRight != 0 || wish.lookUp != 0 ? 0 : m_still + seconds;
    // Without the mouse the camera comes along by itself, so that one can walk with the keys alone.
    if (!fromEyes && m_still > 0.8f && m_movement.speed > 0.3f) {
        const float behind = wrapped(m_yaw - m_viewYaw);
        if (std::abs(behind) < 150 * kRadians) // who walks towards the camera keeps it in front of him
            m_viewYaw = wrapped(m_viewYaw + behind * follow(seconds, 1.1f));
        m_viewPitch += (-8 * kRadians - m_viewPitch) * follow(seconds, 1.5f);
    }
    const float softness = fromEyes ? 0.02f : 0.045f;
    m_softYaw = wrapped(m_softYaw + wrapped(m_viewYaw - m_softYaw) * follow(seconds, softness));
    m_softPitch += (m_viewPitch - m_softPitch) * follow(seconds, softness);
    // His head goes along with the view, as far as a neck can.
    m_movement.lookRight += (std::clamp(wrapped(m_viewYaw - m_yaw), -1.2f, 1.2f) * (std::abs(wrapped(m_viewYaw - m_yaw)) < 2.4f ? 1.0f : 0.0f) - m_movement.lookRight) * follow(seconds, 0.18f);
    m_movement.lookUp += (std::clamp(m_viewPitch + 8 * kRadians, -0.7f, 0.7f) - m_movement.lookUp) * follow(seconds, 0.18f);
}

void Walker::film(float seconds)
{
    const Vec3 feet{m_place.x, m_softY, m_place.z};
    const Axes axes = looking(m_softYaw, m_softPitch);
    m_neck = m_neck + (neckOf(bonesOf(posture())) - m_neck) * follow(seconds, 0.05f);
    m_isTooClose = false;
    if (m_nearness == Nearness::Eyes) { // the camera goes back from here when he wants to see himself
        const Vec3 middle = feet + kUp * m_neck.y, eyes = feet + this->axes().toWorld(m_neck) + axes.toWorld(kEyes);
        m_pose = {mix(middle, eyes, std::max(m_solid(middle, eyes).free - 0.15f, 0.0f) / 0.85f), axes, kFromEyes};
        m_distance = 0.3f;
        m_aside = 0;
        m_high = eyes.y - feet.y;
        m_free = 1;
        return;
    }
    const Behind& view = m_nearness == Nearness::Close ? kClose : kFar;
    const float softly = follow(seconds, 0.12f);
    m_distance += (view.distance - m_distance) * softly;
    m_aside += (view.aside - m_aside) * softly;
    m_high += (1.6f - 0.62f * std::max(m_movement.crouch, m_movement.down) + view.high - m_high) * softly;

    const Vec3 head = feet + kUp * m_high, way = axes.right * m_aside - axes.forward * m_distance;
    const float free = std::max(m_open(head, head + way), 0.12f);
    m_free += (free - m_free) * follow(seconds, free < m_free ? 0.04f : 0.5f); // quickly in front of a wall, and slowly back
    m_isTooClose = length(way) * m_free < kTooClose;
    m_pose = {head + way * m_free, axes, kFieldOfView};
}

unsigned Walker::hidden() const
{
    if (m_nearness == Nearness::Eyes)
        return blur::kHead;
    return m_isTooClose ? blur::kHead | blur::kArms | blur::kBody : 0u;
}

} // namespace camera
