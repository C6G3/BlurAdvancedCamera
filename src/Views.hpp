#pragma once
// The four views and looking around in them. Knows nothing about the game: Game.cpp tells it what the game would show and
// where the car is, and puts into the game what comes out. So the tests can try it without Blur.

#include "Math.hpp"
#include "Settings.hpp"

#include <functional>
#include <optional>

namespace camera {

struct Pose {
    Vec3 position;
    Axes axes;
    float fieldOfView = 1; ///< radians
};

struct Car {
    Vec3 position;
    Axes axes;
    Vec3 velocity; ///< metres per second
    std::optional<Vec3> eyes; ///< where the driver's eyes are, seen from the car, or the passenger's. Nothing: this car has no driver
    bool isMirrored = false;  ///< the player sits on the other side than its driver
};

/// One picture, as the game would show it.
struct Moment {
    float seconds = 0; ///< since the picture before
    Pose shown;        ///< the game's own camera
    Pose behind;       ///< its camera behind the car, also while it shows the one on the bonnet
    bool onBonnet = false; ///< it shows the one on the bonnet
    float stickRight = 0;  ///< the controller's stick for looking around, -1 to 1
    float stickAhead = 0;  ///< -1 alone is also what the key for looking back does: the game's cameras turn round
    bool playerDrives = false; ///< false in the scenes where the game takes the camera
    Car car;
};

struct Result {
    Pose pose;
    bool changed = false;    ///< false: leave the game's own picture as it is
    bool cut = false;        ///< it has nothing to do with the picture before
    bool inside = false;     ///< from the driver's eyes
    bool tailHidden = false; ///< the car's tail isn't in the picture, and neither are the power-ups the game shows there
};

/// How much of the way between two points is free, 0 to 1.
using FreeWay = std::function<float(const Vec3& from, const Vec3& to)>;

class Views {
public:
    Views(const Settings& settings, FreeWay freeWay);

    View view() const { return m_view; }
    /// The next one of the player's order.
    void next();
    void show(View view);
    /// A race starts: from the game's own camera, the first press of the key shows the first view of the order.
    void startOver();

    /// The mouse was moved: steps to the right, and away from the player. `holds`: he keeps the view where it is.
    void look(float right, float ahead, bool holds = false);
    /// Back to the front.
    void lookAhead() { m_yaw = m_pitch = 0; }

    /// The player drives another car: where he wants the cameras in it, and where they are without him.
    void setCar(const Places& own, const Places& addOn);
    /// The mouse was moved while the player moves the camera itself. The wheel moves it up and down.
    void move(float right, float ahead, float wheel);
    /// Undoes `move` for this view.
    void moveBack();
    const Places& own() const { return m_own; }

    const Settings& settings() const { return m_settings; }
    /// Something in the settings is different now. The view stays.
    void setSettings(const Settings& settings);

    Result update(const Moment& now);

private:
    void findPlace();
    Vec3 head() const;
    Settings::Behind behind(View view) const;
    Pose poseOf(View view, const Moment& now, float& share);
    Pose inside(const Moment& now) const;
    Pose around(const Moment& now, const Pose& base, const Settings::Behind& behind, float& share);
    Pose onTheSpot(const Pose& base) const;
    void turn(const Moment& now);

    Settings m_settings;
    FreeWay m_freeWay;
    Places m_own, m_addOn; ///< of this car

    View m_view = View::Normal; ///< what the player has chosen
    std::size_t m_place = 0;    ///< where it stands in the order
    bool m_atStart = true;      ///< the player is back at the game's own camera, so the order begins anew

    View m_shown = View::Normal; ///< what the last picture showed
    View m_before = View::Normal; ///< what it comes from while it changes
    float m_change = 1;          ///< how far the change is, 0 to 1

    float m_yaw = 0, m_pitch = 0;         ///< where the player looks, radians to the right and up
    float m_softYaw = 0, m_softPitch = 0; ///< the same, a little behind
    float m_stickYaw = 0;
    float m_still = 0; ///< seconds since the mouse was moved
    float m_free = 1;  ///< share of the way to the camera that no wall takes
    float m_freeBefore = 1; ///< the same for the view it comes from
};

} // namespace camera
