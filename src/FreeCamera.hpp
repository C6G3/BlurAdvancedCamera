#pragma once
// The camera that flies anywhere, also through walls. Outside it stands in the world; in the player's car it goes along with it, until
// it flies out. Knows nothing about the game, as Views.

#include "Math.hpp"
#include "Settings.hpp"
#include "Views.hpp"

namespace camera {

/// Whether this place is between the seats, the windows and the roof of the car.
bool isInCar(const Vec3& place, const Car& car);

class FreeCamera {
public:
    /// What the player does with it.
    struct Flight {
        Vec3 way;                    ///< to the right, up and ahead, -1 to 1
        bool fast = false;
        float right = 0, ahead = 0;  ///< steps of the mouse that turn the view
        float closer = 0;            ///< notches of its wheel
        bool asBefore = false;       ///< back to how wide the picture was at first
    };

    /// Begins where the player is looking from, and as fast as that moves.
    void begin(const Pose& pose, const Car& car);
    /// The next picture. `speed` is in metres per second.
    Pose update(float seconds, const Flight& flight, float speed, const Settings::Mouse& mouse, const Car& car);

    /// It is in the car and goes along with it.
    bool isCarried() const { return m_isCarried; }

private:
    void stand(const Pose& pose, const Car& car);
    Pose pose(const Car& car) const;
    void turn(float seconds, const Flight& flight, const Settings::Mouse& mouse);
    void getInOrOut(const Car& car);

    bool m_isCarried = false;
    // While it is carried, all of this is seen from the car, otherwise from the world.
    Vec3 m_place;
    float m_yaw = 0, m_pitch = 0;         ///< where it looks, radians to the right and up
    float m_softYaw = 0, m_softPitch = 0; ///< the same, a little behind
    float m_roll = 0;                     ///< how far it leans; goes away
    Vec3 m_flying;                        ///< metres per second, by the keys
    Vec3 m_drift;                         ///< ... and what is left of the car's own movement

    float m_firstView = 1, m_view = 1, m_softView = 1; ///< the field of view, radians
};

} // namespace camera
