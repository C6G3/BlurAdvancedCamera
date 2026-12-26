#include "Views.hpp"

#include <algorithm>

namespace camera {
namespace {

constexpr float kStep = 0.1f * kRadians;   ///< the view turns so far for one step of the mouse
constexpr float kSoftness = 0.045f;        ///< seconds the view is behind the mouse
constexpr float kReturn = 0.45f;           ///< seconds the way back takes
constexpr float kReturnSpeed = 2;          ///< metres per second: in a standing car the view stays where it is
constexpr float kChange = 0.35f;           ///< seconds from one camera behind the car to another
constexpr float kMiddle = 1.0f;            ///< metres above the car's own middle: what the cameras behind it circle around
constexpr float kWayOut = 1.2f;            ///< share per second by which the camera goes back out behind a wall
constexpr float kNearest = 0.25f;          ///< a wall never brings it closer than this share
constexpr float kOverRoof = 0.8f;          ///< metres it would rise until it is at the car's middle: it looks over the roof

constexpr float kInsideYaw = 125 * kRadians, kInsideUp = 45 * kRadians, kInsideDown = 50 * kRadians;
constexpr float kLowest = -4 * kRadians, kHighest = 78 * kRadians; ///< of the cameras behind the car, seen from the car

constexpr float kMoveStep = 0.002f; ///< metres for one step of the mouse
constexpr float kWheelStep = 0.02f; ///< metres for one notch

bool isBehind(View view) { return view != View::Interior; }

bool looksBack(const Moment& now) { return now.stickAhead < -0.9f && std::abs(now.stickRight) < 0.3f; }

float smooth(float share) { return share * share * (3 - 2 * share); }

} // namespace

Views::Views(const Settings& settings, FreeWay freeWay) : m_freeWay(std::move(freeWay))
{
    setSettings(settings);
    startOver();
    if (m_settings.remember)
        show(m_settings.last);
}

void Views::setSettings(const Settings& settings)
{
    m_settings = settings;
    if (m_settings.order.empty())
        m_settings.order = Settings{}.order;
    findPlace();
}

/// Where the view stands in the order now. One that isn't in there leaves the place where it was.
void Views::findPlace()
{
    const auto place = std::ranges::find(m_settings.order, m_view);
    m_place = place != m_settings.order.end() ? static_cast<std::size_t>(place - m_settings.order.begin()) : m_place % m_settings.order.size();
}

void Views::startOver()
{
    m_atStart = m_atStart || m_view == View::Normal;
    m_yaw = m_pitch = m_softYaw = m_softPitch = 0;
}

void Views::next()
{
    const std::vector<View>& order = m_settings.order;
    m_place = m_atStart ? 0 : (m_place + 1) % order.size();
    if (order[m_place] == m_view) // he wants to see another one
        m_place = (m_place + 1) % order.size();
    m_atStart = false;
    m_view = order[m_place];
}

void Views::show(View view)
{
    m_view = view;
    m_atStart = view == View::Normal;
    findPlace();
}

void Views::look(float right, float ahead, bool holds)
{
    if (!m_settings.mouse.looksAround)
        return;
    const float step = kStep * m_settings.mouse.sensitivity;
    m_yaw = wrapped(m_yaw + right * step);
    m_pitch += (m_settings.mouse.invertY ? -ahead : ahead) * step;
    if (holds || right != 0 || ahead != 0)
        m_still = 0;
}

void Views::setCar(const Places& own, const Places& addOn)
{
    m_own = own;
    m_addOn = addOn;
}

/// Metres the driver's head is moved by in this car.
Vec3 Views::head() const { return m_own.interior.value_or(m_addOn.interior.value_or(m_settings.interior.head)); }

Settings::Behind Views::behind(View view) const
{
    return view == View::Far ? m_own.far_.value_or(m_addOn.far_.value_or(m_settings.far_)) : m_own.close.value_or(m_addOn.close.value_or(m_settings.close));
}

void Views::move(float right, float ahead, float wheel)
{
    if (m_view == View::Normal || (right == 0 && ahead == 0 && wheel == 0))
        return;
    if (m_view == View::Interior) {
        const Vec3 to = head() + Vec3{right * kMoveStep, wheel * kWheelStep, ahead * kMoveStep};
        m_own.interior = {std::clamp(to.x, -1.0f, 1.0f), std::clamp(to.y, -0.6f, 0.6f), std::clamp(to.z, -1.0f, 1.0f)};
        return;
    }
    const Settings::Behind from = behind(m_view);
    (m_view == View::Far ? m_own.far_ : m_own.close) = {std::clamp(from.distance - ahead * kMoveStep, 0.3f, 4.0f),
                                                       std::clamp(from.height + wheel * kWheelStep * 2, -1.0f, 4.0f)};
}

void Views::moveBack()
{
    if (m_view == View::Interior)
        m_own.interior.reset();
    else if (m_view == View::Far)
        m_own.far_.reset();
    else if (m_view == View::Close)
        m_own.close.reset();
}

/// Brings the angles up to date.
void Views::turn(const Moment& now)
{
    m_still += now.seconds;
    const float patience = m_settings.mouse.returnAfter;
    if (patience > 0 && m_still > patience && now.car.speed > kReturnSpeed) {
        const float left = 1 - follow(now.seconds, kReturn);
        m_yaw *= left;
        m_pitch *= left;
    }
    if (m_shown == View::Interior || (m_shown == View::Normal && now.onBonnet)) {
        m_yaw = std::clamp(m_yaw, -kInsideYaw, kInsideYaw);
        m_pitch = std::clamp(m_pitch, -kInsideDown, kInsideUp);
        m_softYaw += (m_yaw - m_softYaw) * follow(now.seconds, kSoftness);
    }
    else
        m_softYaw = wrapped(m_softYaw + wrapped(m_yaw - m_softYaw) * follow(now.seconds, kSoftness));
    m_softPitch += (m_pitch - m_softPitch) * follow(now.seconds, kSoftness);

    const bool stick = now.stickRight * now.stickRight + now.stickAhead * now.stickAhead > 0.04f;
    const float aim = stick ? std::atan2(now.stickRight, now.stickAhead) : 0.0f;
    m_stickYaw = wrapped(m_stickYaw + wrapped(aim - m_stickYaw) * follow(now.seconds, 0.07f));
}

Pose Views::inside(const Moment& now) const
{
    Pose pose;
    pose.position = now.car.position + now.car.axes.toWorld(*now.car.eyes + head());
    pose.axes = now.car.axes.axesToWorld(looking(m_softYaw + m_stickYaw, m_softPitch));
    pose.fieldOfView = m_settings.interior.fieldOfView * kRadians;
    return pose;
}

/// The camera on the bonnet stays where it is and only turns.
Pose Views::onTheSpot(const Pose& base) const
{
    Pose pose = base;
    pose.axes = base.axes.axesToWorld(looking(m_softYaw, m_softPitch));
    return pose;
}

/// The game's camera behind the car, carried around it as a whole. With no angle and no distance of its own it is just that.
/// `share` is how much of the way out to the camera is free; it goes back up slowly.
Pose Views::around(const Moment& now, const Pose& base, const Settings::Behind& behind, float& share)
{
    const Vec3 middle = now.car.position + kUp * kMiddle;
    Vec3 way = turnedAround(base.position - middle, kUp, m_softYaw);
    Pose pose = base;
    pose.axes = base.axes.turnedAround(kUp, m_softYaw);

    const Vec3 flat = normalized({pose.axes.forward.x, 0, pose.axes.forward.z}, now.car.axes.forward);
    const Vec3 right = cross(kUp, flat);
    const float high = std::asin(std::clamp(normalized(way, kUp).y, -1.0f, 1.0f)); // how high the camera is, as an angle
    const float up = std::clamp(m_softPitch, high - kHighest, std::max(0.0f, high - kLowest));
    m_pitch = std::clamp(m_pitch, high - kHighest, std::max(0.0f, high - kLowest));
    way = turnedAround(way, right, -up); // looking up brings the camera down
    pose.axes = pose.axes.turnedAround(right, -up);

    way = way * behind.distance + kUp * behind.height;
    const bool asTheGame = behind.distance == 1 && behind.height == 0 && std::abs(m_softYaw) < 0.01f && std::abs(up) < 0.01f;
    const float free = asTheGame ? 1.0f : std::max(m_freeWay(middle, middle + way), kNearest); // it has looked for walls itself
    share = free < share ? free : std::min(free, share + kWayOut * now.seconds);
    pose.position = middle + way * share + kUp * (kOverRoof * (1 - share));
    return pose;
}

Pose Views::poseOf(View view, const Moment& now, float& share)
{
    switch (view) {
    case View::Interior:
        return inside(now);
    case View::Far:
    case View::Close:
        return around(now, now.behind, behind(view), share);
    default:
        return now.onBonnet ? onTheSpot(now.shown) : around(now, now.shown, {1, 0}, share);
    }
}

Result Views::update(const Moment& now)
{
    View wanted = now.playerDrives ? m_view : View::Normal;
    // Behind the driver is only his seat, so the game's own camera is what looks back.
    if (wanted == View::Interior && (!now.car.eyes || looksBack(now)))
        wanted = View::Normal;

    Result result;
    if (wanted != m_shown) {
        // Between two cameras behind the car it glides; into the car and out of it, it cuts.
        result.cut = !isBehind(wanted) || !isBehind(m_shown) || now.onBonnet;
        if (result.cut) {
            m_yaw = m_pitch = m_softYaw = m_softPitch = 0;
            m_free = 1;
        }
        m_before = m_shown;
        m_freeBefore = m_free;
        m_shown = wanted;
        m_change = result.cut ? 1.0f : 0.0f;
    }
    if (!now.playerDrives)
        m_yaw = m_pitch = m_softYaw = m_softPitch = 0;
    turn(now);

    result.pose = poseOf(m_shown, now, m_free);
    if (m_change < 1) {
        m_change = std::min(1.0f, m_change + now.seconds / kChange);
        const Pose before = poseOf(m_before, now, m_freeBefore);
        const float share = smooth(m_change);
        result.pose.position = mix(before.position, result.pose.position, share);
        result.pose.axes = mix(before.axes, result.pose.axes, share);
        result.pose.fieldOfView = before.fieldOfView + (result.pose.fieldOfView - before.fieldOfView) * share;
    }
    result.inside = m_shown == View::Interior;
    result.tailHidden = result.inside || m_shown == View::Close;
    const bool turned = std::abs(m_softYaw) > 1e-4f || std::abs(m_softPitch) > 1e-4f;
    result.changed = m_shown != View::Normal || m_change < 1 || turned;
    return result;
}

} // namespace camera
