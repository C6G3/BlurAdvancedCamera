#include "FreeCamera.hpp"

#include <algorithm>
#include <cmath>

namespace camera {
namespace {

constexpr float kTurnSoftness = 0.045f; ///< seconds the view is behind the mouse, as in the other views
constexpr float kFlySoftness = 0.11f;   ///< seconds until it flies as fast as the keys say, and until it stands again
constexpr float kDriftSoftness = 0.3f;  ///< seconds the car's own movement lasts after it has left the car
constexpr float kLevelSoftness = 0.25f; ///< seconds until it stands upright
constexpr float kZoomSoftness = 0.08f;
constexpr float kFast = 4;              ///< times as fast with the key for that
constexpr float kInCar = 0.15f;         ///< so much of its speed is left between the seats
constexpr float kSteepest = 89 * kRadians;
constexpr float kNarrowest = 8 * kRadians, kWidest = 110 * kRadians;
constexpr float kNotch = 0.9f;          ///< of the wheel: so much of the view is left
constexpr float kSameSpeed = 5;         ///< metres per second: a car that drives by doesn't take the camera along

} // namespace

bool isInCar(const Vec3& place, const Car& car)
{
    if (!car.eyes)
        return false;
    // From the driver's eyes it is about as far to the roof, the windows and the pedals in all cars.
    const Vec3 seen = car.axes.toLocal(place - car.position), eyes = *car.eyes;
    return std::abs(seen.x) < 0.95f && seen.y > eyes.y - 1.0f && seen.y < eyes.y + 0.32f && seen.z > eyes.z - 1.3f && seen.z < eyes.z + 1.25f;
}

void FreeCamera::begin(const Pose& pose, const Car& car)
{
    *this = {};
    m_firstView = m_view = m_softView = pose.fieldOfView;
    m_isCarried = isInCar(pose.position, car);
    m_drift = m_isCarried ? Vec3{} : car.velocity;
    stand(pose, car);
}

/// Takes over a pose of the world.
void FreeCamera::stand(const Pose& pose, const Car& car)
{
    Axes axes = pose.axes;
    m_place = pose.position;
    if (m_isCarried) {
        axes = {car.axes.toLocal(axes.right), car.axes.toLocal(axes.up), car.axes.toLocal(axes.forward)};
        m_place = car.axes.toLocal(m_place - car.position);
    }
    m_yaw = m_softYaw = std::atan2(axes.forward.x, axes.forward.z);
    m_pitch = m_softPitch = std::asin(std::clamp(axes.forward.y, -1.0f, 1.0f));
    const Axes upright = looking(m_yaw, m_pitch);
    m_roll = std::atan2(-dot(axes.up, upright.right), dot(axes.up, upright.up));
}

Pose FreeCamera::pose(const Car& car) const
{
    Axes axes = looking(m_softYaw, m_softPitch);
    axes = axes.turnedAround(axes.forward, m_roll);
    if (m_isCarried)
        return {car.position + car.axes.toWorld(m_place), car.axes.axesToWorld(axes), m_softView};
    return {m_place, axes, m_softView};
}

void FreeCamera::turn(float seconds, const Flight& flight, const Settings::Mouse& mouse)
{
    // Close to something far away, the same step of the mouse has to turn less.
    const float step = kMouseStep * mouse.sensitivity * std::min(1.0f, m_softView / m_firstView);
    m_yaw = wrapped(m_yaw + flight.right * step);
    m_pitch = std::clamp(m_pitch + (mouse.invertY ? -flight.ahead : flight.ahead) * step, -kSteepest, kSteepest);
    m_softYaw = wrapped(m_softYaw + wrapped(m_yaw - m_softYaw) * follow(seconds, kTurnSoftness));
    m_softPitch += (m_pitch - m_softPitch) * follow(seconds, kTurnSoftness);
    m_roll -= m_roll * follow(seconds, kLevelSoftness);

    m_view = flight.asBefore ? m_firstView : std::clamp(m_view * std::pow(kNotch, flight.closer), kNarrowest, kWidest);
    m_softView += (m_view - m_softView) * follow(seconds, kZoomSoftness);
}

/// Out of the car it keeps for a moment how fast that was. A car that stands still, or drives beside it, takes it along again.
void FreeCamera::getInOrOut(const Car& car)
{
    const Pose now = pose(car);
    const bool isInside = isInCar(now.position, car);
    if (isInside == m_isCarried)
        return;
    if (!isInside) {
        m_isCarried = false;
        m_flying = car.axes.toWorld(m_flying);
        m_drift = car.velocity;
        stand(now, car);
    }
    else if (length(m_flying + m_drift - car.velocity) < kSameSpeed) {
        m_isCarried = true;
        m_flying = car.axes.toLocal(m_flying);
        m_drift = {};
        stand(now, car);
    }
}

Pose FreeCamera::update(float seconds, const Flight& flight, float speed, const Settings::Mouse& mouse, const Car& car)
{
    turn(seconds, flight, mouse);

    // Up is always up, wherever it looks.
    const Axes look = looking(m_softYaw, m_softPitch);
    Vec3 way = look.right * flight.way.x + kUp * flight.way.y + look.forward * flight.way.z;
    if (length(way) > 1)
        way = normalized(way, way);
    const Vec3 wanted = way * (speed * (flight.fast ? kFast : 1) * (m_isCarried ? kInCar : 1));
    m_flying = mix(m_flying, wanted, follow(seconds, kFlySoftness));
    m_drift = m_drift * (1 - follow(seconds, kDriftSoftness));
    m_place = m_place + (m_flying + m_drift) * seconds;
    getInOrOut(car); // for the next picture: in this one the car has moved already
    return pose(car);
}

} // namespace camera
