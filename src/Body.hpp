#pragma once
// A person's body outside of a car: how he stands, walks, runs, crouches, jumps and sits. All drivers of the game have the same bones
// (igm_driver_ml.skeleton), so one body fits everybody. Knows nothing about the running game.
//
// A posture says how each bone is turned; where it is follows from that. So any other movement, such as a wave of the hand, is just
// one more function that gives a posture, and mix() leads from one to the other.

#include "Math.hpp"
#include "game/Cameras.hpp"

#include <array>
#include <cstddef>

namespace camera {

namespace bone {
enum : std::size_t {
    Root, Hips, LeftBelt, RightBelt, LeftThigh, Spine, RightThigh, LeftShin, LeftFoot, LeftToes, Spine1, Spine2, Neck, LeftShoulder,
    RightShoulder, Head, HeadPoint, LeftArm, LeftForearm, LeftHand, LeftFingers, LeftThumb, LeftFingertips, RightArm, RightForearm,
    RightHand, RightFingers, RightThumb, RightFingertips, RightShin, RightFoot, RightToes, Count
};
}

/// Seen from the person: x is his right side, y up, z ahead. 0 is the ground between his feet.
struct Posture {
    Vec3 hips;                             ///< where their middle is
    std::array<Axes, bone::Count> turns{}; ///< each bone, against how it was made
};

Posture mix(const Posture& from, const Posture& to, float share);

/// What his body does at one moment.
struct Movement {
    float time = 0;    ///< seconds, for breathing
    float phase = 0;   ///< of the two steps, 0 to 1. At 0 the left heel comes down
    float speed = 0;   ///< metres per second
    float crouch = 0;  ///< 0 to 1
    float air = 0;     ///< 0 on the ground, 1 while he flies
    float dip = 0;     ///< metres he goes down in his knees, after a jump
    float turning = 0; ///< radians per second to the right: he leans into it
    float lookRight = 0, lookUp = 0; ///< his head, radians
    float down = 0;    ///< 0 upright, 1 flat on the ground: something has thrown him down
    bool onFace = false; ///< ... or on his back
};

/// How many pairs of steps a second he takes at this speed: that is how fast the phase goes.
float stepsPerSecond(float speed, float crouch);
Posture moving(const Movement& movement);

using Bones = std::array<blur::Skin::Bone, blur::kDriverBones>;
static_assert(bone::Count == blur::kDriverBones);

/// The way the game writes down a posture. The belts, which held him in his seat, are gone.
Bones bonesOf(const Posture& posture);

/// Where his head turns on his neck, seen as in Posture.
Vec3 neckOf(const Bones& bones);

/// Somebody who sits like this driver, but with his hands on his legs. `mirrored`: on the other side of the car.
Bones asPassenger(const Bones& driver, bool mirrored);

} // namespace camera
