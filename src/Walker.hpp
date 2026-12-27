#pragma once
// Somebody on foot: gravity, walls, steps, cars that push him away, and the camera behind him. Knows nothing about the game: it only
// asks whether a way is free. Body.cpp says what his body does meanwhile.

#include "Body.hpp"
#include "Math.hpp"
#include "Settings.hpp"
#include "Views.hpp"

#include <functional>
#include <span>
#include <vector>

namespace camera {

/// What is in the way from one point to another.
struct Contact {
    float free = 1; ///< the share of the way until there
    Vec3 normal = kUp; ///< where that surface points
};
using Feeler = std::function<Contact(const Vec3& from, const Vec3& to)>;

/// How near the camera is: in his eyes, close behind him, or farther away.
enum class Nearness { Eyes, Close, Far };

/// On foot and in the car the camera is equally near. The game's own view and the close one are the same on foot.
Nearness nearnessOf(View view);
/// All three, in the order that the player has chosen for the views of his car: on foot his key goes through them as it does there.
std::vector<Nearness> nearnessesIn(const std::vector<View>& order);
/// The one after this.
Nearness nextOf(Nearness now, const std::vector<View>& order);

class Walker {
public:
    /// Feels with `solid` for all that is in his way, cars as well, and with `open` how far the camera may go.
    Walker(Feeler solid, FreeWay open) : m_solid(std::move(solid)), m_open(std::move(open)) {}

    /// What the player wants.
    struct Wish {
        float right = 0, ahead = 0;   ///< -1 to 1, seen from the camera
        bool sprints = false, crouches = false, jumps = false;
        float lookRight = 0, lookUp = 0; ///< steps of the mouse
        bool holds = false;              ///< he keeps the view where it is
    };

    /// Stands there from now on and looks to `forward`, and so does the camera. Who comes out of a car that drives has its speed, and falls.
    void begin(const Vec3& place, const Vec3& forward, const Vec3& velocity = {});
    /// `cars` are those close by.
    void update(float seconds, const Wish& wish, const Settings::Foot& foot, const Settings::Mouse& mouse, std::span<const Car> cars);
    void setNearness(Nearness nearness) { m_nearness = nearness; }
    Nearness nearness() const { return m_nearness; }

    Pose camera() const { return m_pose; }
    Vec3 place() const { return {m_place.x, m_softY, m_place.z}; } ///< of his feet
    Axes axes() const { return looking(m_yaw, 0); }
    // The same for somebody who sees him from another PC:
    Vec3 velocity() const { return {m_velocity.x, m_isOnGround ? 0 : m_velocity.y, m_velocity.z}; }
    float yaw() const { return m_yaw; }
    float steps() const { return m_steps; } ///< how fast Movement::phase goes, for one second
    const Movement& movement() const { return m_movement; }
    Posture posture() const { return moving(m_movement); }
    bool isLost() const { return m_falling > 4; } ///< he has fallen out of the world
    bool isDown() const { return m_movement.down > 0; } ///< a car has thrown him down
    /// What of him the camera would see from the inside: blur::Part.
    unsigned hidden() const;

private:
    void walk(float seconds, const Wish& wish, const Settings::Foot& foot);
    Vec3 slide(Vec3 way) const;
    void keepAway();
    void pushAway(std::span<const Car> cars);
    void throwDown(const Vec3& way);
    void lie(float seconds);
    void stand(float seconds, bool jumps);
    void look(float seconds, const Wish& wish, const Settings::Mouse& mouse);
    void film(float seconds);

    Feeler m_solid;
    FreeWay m_open;

    Vec3 m_place, m_velocity;
    float m_yaw = 0;              ///< where he looks
    bool m_isOnGround = true;
    float m_falling = 0;          ///< seconds
    float m_softY = 0;            ///< his height, without the jerks of a kerb
    bool m_isThrown = false;      ///< he falls, or lies there
    float m_lies = 0;             ///< seconds
    float m_fallsYaw = 0;         ///< while he flies he turns there
    float m_steps = 0;
    Movement m_movement;

    Nearness m_nearness = Nearness::Close;
    float m_viewYaw = 0, m_viewPitch = 0, m_softYaw = 0, m_softPitch = 0;
    float m_still = 0;            ///< seconds since the mouse was moved
    float m_distance = 0, m_aside = 0, m_free = 1, m_high = 1.6f;
    Vec3 m_neck;                  ///< seen from him, a little behind: not with every shake of his steps
    bool m_isTooClose = false;    ///< something behind him has brought the camera up to his head
    Pose m_pose;
};

} // namespace camera
