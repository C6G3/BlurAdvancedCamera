#include "Body.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace camera {
namespace {

using namespace bone;

constexpr Vec3 kRight{1, 0, 0}, kAhead{0, 0, 1};

struct Joint {
    std::size_t parent;
    Vec3 place;
};

/// Where every bone begins, as the bodies were made: standing, with the arms a little away.
const std::array<Joint, Count> kJoints = [] {
    std::array<Joint, Count> joints{};
    joints[Root] = {Root, {}};
    joints[Hips] = {Root, {0, 0.873f, 0.032f}};
    joints[Spine] = {Hips, {0, 0.962f, 0.032f}};
    joints[Spine1] = {Spine, {0, 1.068f, 0.035f}};
    joints[Spine2] = {Spine1, {0, 1.181f, 0.040f}};
    joints[Neck] = {Spine2, {0, 1.433f, 0.052f}};
    joints[Head] = {Neck, {0, 1.537f, 0.077f}};
    joints[HeadPoint] = {Head, {0, 1.556f, 0.817f}};
    // The left side. The right one is the same, mirrored.
    joints[LeftBelt] = {Root, {-0.164f, 1.152f, -0.111f}};
    joints[LeftThigh] = {Hips, {-0.093f, 0.865f, 0.047f}};
    joints[LeftShin] = {LeftThigh, {-0.122f, 0.468f, 0.059f}};
    joints[LeftFoot] = {LeftShin, {-0.150f, 0.074f, 0.001f}};
    joints[LeftToes] = {LeftFoot, {-0.155f, -0.003f, 0.119f}};
    joints[LeftShoulder] = {Spine2, {-0.045f, 1.402f, 0.041f}};
    joints[LeftArm] = {LeftShoulder, {-0.165f, 1.372f, 0.040f}};
    joints[LeftForearm] = {LeftArm, {-0.385f, 1.200f, 0.043f}};
    joints[LeftHand] = {LeftForearm, {-0.565f, 1.055f, 0.153f}};
    joints[LeftFingers] = {LeftHand, {-0.624f, 1.001f, 0.202f}};
    joints[LeftThumb] = {LeftHand, {-0.567f, 1.028f, 0.195f}};
    joints[LeftFingertips] = {LeftFingers, {-0.642f, 0.970f, 0.218f}};
    constexpr std::size_t kSides[][3] = {{LeftBelt, RightBelt, Root}, {LeftThigh, RightThigh, Hips}, {LeftShin, RightShin, RightThigh},
                                         {LeftFoot, RightFoot, RightShin}, {LeftToes, RightToes, RightFoot}, {LeftShoulder, RightShoulder, Spine2},
                                         {LeftArm, RightArm, RightShoulder}, {LeftForearm, RightForearm, RightArm}, {LeftHand, RightHand, RightForearm},
                                         {LeftFingers, RightFingers, RightHand}, {LeftThumb, RightThumb, RightHand}, {LeftFingertips, RightFingertips, RightFingers}};
    for (const auto& [left, right, parent] : kSides) {
        const Vec3& place = joints[left].place;
        joints[right] = {parent, {-place.x, place.y, place.z}};
    }
    return joints;
}();

constexpr std::size_t kMirrored[Count] = {Root, Hips, RightBelt, LeftBelt, RightThigh, Spine, LeftThigh, RightShin, RightFoot, RightToes, Spine1, Spine2,
                                          Neck, RightShoulder, LeftShoulder, Head, HeadPoint, RightArm, RightForearm, RightHand, RightFingers, RightThumb,
                                          RightFingertips, LeftArm, LeftForearm, LeftHand, LeftFingers, LeftThumb, LeftFingertips, LeftShin, LeftFoot, LeftToes};

Vec3 made(std::size_t bone) { return kJoints[bone].place; }
/// From where a bone begins to the next one.
Vec3 madeWay(std::size_t bone, std::size_t next) { return made(next) - made(bone); }

/// 0 below `from`, 1 above `to`, and soft in between.
float soft(float from, float to, float value)
{
    const float share = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
    return share * share * (3 - 2 * share);
}

float mix(float a, float b, float share) { return a + (b - a) * share; }

/// The smaller one, without a corner where they meet: there it is up to a quarter of `softness` less.
float softMinimum(float a, float b, float softness)
{
    const float meets = std::max(softness - std::abs(a - b), 0.0f) / softness;
    return std::min(a, b) - meets * meets * softness / 4;
}

/// Leaning ahead by so much; for a foot: its heel goes up.
Axes leaning(float angle) { return Axes{}.turnedAround(kRight, angle); }
Axes turned(float yaw) { return Axes{}.turnedAround(kUp, yaw); }

/// The turn that brings one direction to another; `reference` says how it is turned around itself.
Axes turnBetween(const Vec3& from, const Vec3& fromReference, const Vec3& to, const Vec3& toReference)
{
    struct Frame {
        Vec3 along, across, third;
    };
    const auto frameOf = [](const Vec3& direction, const Vec3& reference) {
        const Vec3 along = normalized(direction, kUp);
        const Vec3 across = normalized(reference - along * dot(reference, along), kAhead);
        return Frame{along, across, cross(along, across)};
    };
    const Frame a = frameOf(from, fromReference), b = frameOf(to, toReference);
    const auto image = [&](const Vec3& v) { return b.along * dot(a.along, v) + b.across * dot(a.across, v) + b.third * dot(a.third, v); };
    return {image(kRight), image(kUp), image(kAhead)};
}

/// Two bones that reach from one place to another, as a leg or an arm does: how they are turned. `bend` is where the joint between them
/// points. What is too far away isn't reached.
struct Reach {
    Axes upper, lower;
    Vec3 middle, end;
};
Reach reach(std::size_t upper, std::size_t lower, std::size_t end, const Vec3& from, const Vec3& to, const Vec3& bend, const Vec3& reference)
{
    const Vec3 upperMade = madeWay(upper, lower), lowerMade = madeWay(lower, end);
    const float a = length(upperMade), b = length(lowerMade);
    const Vec3 direction = normalized(to - from, kUp * -1);
    const float distance = std::clamp(length(to - from), std::abs(a - b) + 0.02f, (a + b) * 0.9985f);
    const float along = (a * a + distance * distance - b * b) / (2 * distance);
    const Vec3 out = normalized(bend - direction * dot(bend, direction), kAhead);

    Reach result;
    result.middle = from + direction * along + out * std::sqrt(std::max(0.0f, a * a - along * along));
    result.end = from + direction * distance;
    result.upper = turnBetween(upperMade, reference, result.middle - from, out);
    result.lower = turnBetween(lowerMade, reference, result.end - result.middle, out);
    return result;
}

// ---- steps ----

constexpr float kSole = 0.013f;                    ///< the shoes go so far below the ground the body was made on
constexpr Vec3 kAnkleFromBall{0, 0.077f, -0.118f}; ///< over it the heel goes up...
constexpr Vec3 kAnkleFromHeel{0, 0.087f, 0.055f};  ///< ... and over this one it comes down

/// How he goes at one speed.
struct Gait {
    float standing;       ///< the share of the time that a foot is on the ground
    float ahead, behind;  ///< metres from his middle where it comes down and where it leaves
    float comesDown, leaves; ///< how the foot is turned then, radians
    float lift, heel;     ///< how high it goes on the way, and how far its heel goes up there
    float pace;           ///< metres on the way ahead, at the speed of the ground
};

float runningAt(float speed) { return soft(2.2f, 5, speed); }

Gait gaitOf(float speed, float crouch)
{
    const float run = runningAt(speed), goes = soft(0, 1.0f, speed);
    Gait gait;
    gait.standing = mix(0.60f, 0.23f, run);
    const float steps = stepsPerSecond(speed, crouch);
    const float whole = speed * gait.standing / steps;
    gait.ahead = whole * mix(0.5f, 0.42f, run);
    gait.behind = gait.ahead - whole;
    gait.comesDown = mix(-20, -4, std::max(run, crouch)) * goes * kRadians;
    gait.leaves = mix(mix(46, 58, run), 34, crouch) * goes * kRadians;
    gait.lift = mix(mix(0.045f, 0.24f, run), 0.07f, crouch) * goes;
    gait.heel = mix(0, 45, run) * kRadians;
    gait.pace = std::min(speed * (1 - gait.standing) / steps, whole * 0.9f);
    return gait;
}

struct Foot {
    float ahead = 0, up = 0; ///< of the whole foot, from where it stands when he does
    float turn = 0;          ///< its heel is up by so much
    float away = 0;          ///< 0 while it stands on the ground, then more and more, and less again
};

Foot footAt(float phase, const Gait& gait)
{
    phase -= std::floor(phase);
    if (phase < gait.standing) {
        const float u = phase / gait.standing;
        return {mix(gait.ahead, gait.behind, u), 0, gait.comesDown * (1 - soft(0, 0.2f, u)) + gait.leaves * std::pow(soft(0.45f, 1.0f, u), 1.3f), 0};
    }
    // Through the air, and at both ends as fast as the ground.
    const float u = (phase - gait.standing) / (1 - gait.standing), u2 = u * u, u3 = u2 * u;
    const float ahead = (2 * u3 - 3 * u2 + 1) * gait.behind + (3 * u2 - 2 * u3) * gait.ahead - (u3 - 2 * u2 + u + u3 - u2) * gait.pace;
    const float turn = gait.leaves * (1 - soft(0.1f, 0.65f, u)) + gait.heel * soft(0, 0.3f, u) * (1 - soft(0.35f, 0.8f, u)) + gait.comesDown * soft(0.6f, 0.95f, u);
    return {ahead, gait.lift * std::sin(kPi * std::pow(u, 0.8f)), turn, std::min(u, 1 - u)};
}

/// Where the ankle is above a foot that is turned like this: it goes over its ball, or over its heel.
Vec3 ankleOf(const Foot& foot, float side, float yaw)
{
    const Vec3 from = foot.turn > 0 ? kAnkleFromBall : kAnkleFromHeel;
    const Vec3 flat{0, made(LeftFoot).y + kSole, made(LeftFoot).z};
    const Vec3 moved = leaning(foot.turn).toWorld(from) - from;
    return Vec3{side, 0, foot.ahead} + turned(yaw).toWorld(flat + moved) + kUp * foot.up;
}

} // namespace

float stepsPerSecond(float speed, float crouch)
{
    return (0.78f + 0.2f * std::min(speed, 2.2f) + 0.085f * std::max(speed - 2.2f, 0.0f)) * mix(1, 1.15f, crouch);
}

Posture mix(const Posture& from, const Posture& to, float share)
{
    Posture result;
    result.hips = mix(from.hips, to.hips, share);
    for (std::size_t i = 0; i < Count; ++i)
        result.turns[i] = mix(from.turns[i], to.turns[i], share);
    return result;
}

namespace {

/// He tips over backwards, or on his face, with his arms out. Up again he comes over his knees, see bentWhileDown().
Posture fallen(Posture body, const Movement& now)
{
    constexpr float kFlat = 84 * kRadians, kHips = 0.17f; // metres: so thick he is, lying
    const float angle = kFlat * soft(0.3f, 1, now.down) * (now.onFace ? 1.0f : -1.0f);
    body.hips.y = mix(body.hips.y, kHips, soft(0.42f, 1, now.down)); // he sits down only when his legs are out of the way
    for (Axes& turn : body.turns)
        turn = turn.turnedAround(kRight, angle);
    return body;
}

float bentWhileDown(float down) { return soft(0, 0.35f, down) * (1 - soft(0.55f, 1, down)); }

} // namespace

Posture moving(const Movement& asked)
{
    Movement now = asked;
    now.crouch = std::max(now.crouch, bentWhileDown(now.down));
    const float armsUp = std::max(now.air, 0.45f * soft(0.5f, 1, now.down));
    const Gait gait = gaitOf(now.speed, now.crouch);
    const float run = runningAt(now.speed), goes = soft(0, 1.0f, now.speed), still = 1 - goes;
    const float round = 2 * kPi * now.phase, stepSwing = std::cos(round); // 1 when the left foot comes down, -1 when the right one does
    const float breath = std::sin(now.time * 1.6f);
    Posture body;

    // Feet. Standing, they are where they were made; going, closer together.
    const float side = mix(mix(0.13f, 0.055f, goes), 0.12f, now.crouch * still), outward = mix(9, 4, goes) * kRadians;
    Foot feet[2] = {footAt(now.phase, gait), footAt(now.phase + 0.5f, gait)};
    Vec3 ankles[2] = {ankleOf(feet[0], -side, -outward), ankleOf(feet[1], side, outward)};

    // Hips: up and down with every step, to the foot that stands, and turned with the legs.
    const float bob = mix(-0.016f, 0.03f, run) * std::cos(2 * round) * goes;
    float high = made(Hips).y + kSole - mix(mix(0.006f, 0.022f, goes), 0.075f, run) - 0.30f * now.crouch - now.dip + bob;
    const float sway = -mix(0.022f, 0.008f, run) * std::sin(round) * goes + 0.006f * std::sin(now.time * 0.7f) * still;
    const float lean = (mix(2, 13, run) * goes + 34 * now.crouch) * kRadians;
    const float aside = std::clamp(now.turning * now.speed * 0.035f, -0.3f, 0.3f);
    const float hipYaw = mix(7, 9, run) * kRadians * stepSwing * goes, chestYaw = -hipYaw * mix(0.9f, 1.3f, run);
    const auto trunk = [&](float leanShare, float yaw) {
        return turned(yaw).turnedAround(kRight, lean * leanShare).turnedAround(kAhead, -aside);
    };
    const Axes hips = trunk(0.35f, hipYaw).turnedAround(kAhead, -2.5f * kRadians * std::sin(round) * goes);
    const auto hipJoint = [&](std::size_t thigh) { return hips.toWorld(made(thigh) - made(Hips)); };
    const std::size_t thighs[2] = {LeftThigh, RightThigh}, shins[2] = {LeftShin, RightShin}, soles[2] = {LeftFoot, RightFoot}, toes[2] = {LeftToes, RightToes};
    body.hips = {sway, 0, made(Hips).z - 0.07f * now.crouch - 0.02f * lean};
    const float leg = length(madeWay(LeftThigh, LeftShin)) + length(madeWay(LeftShin, LeftFoot));
    for (int i = 0; i < 2; ++i) { // a foot on the ground stays there, so the hips come down as far as its leg wants
        const Vec3 way = ankles[i] - (body.hips + hipJoint(thighs[i]));
        const float flat = way.x * way.x + way.z * way.z, longest = leg * 0.994f;
        const float limit = ankles[i].y + std::sqrt(std::max(0.05f, longest * longest - flat)) - hipJoint(thighs[i]).y + 0.5f * feet[i].away;
        high = softMinimum(high, limit, 0.02f);
    }
    // In the air one leg goes ahead, and both are drawn up.
    const Vec3 inAir[2] = {{-0.10f, 0.32f, 0.24f}, {0.11f, 0.20f, -0.20f}};
    const float turnInAir[2] = {10 * kRadians, 40 * kRadians};
    body.hips.y = high;
    for (int i = 0; i < 2; ++i) {
        ankles[i] = mix(ankles[i], inAir[i], now.air);
        const float turn = mix(feet[i].turn, turnInAir[i], now.air), yaw = i == 0 ? -outward : outward;
        const Vec3 bend = normalized(hips.forward + kRight * (i == 0 ? -0.12f : 0.12f), kAhead);
        const Reach reached = reach(thighs[i], shins[i], soles[i], body.hips + hipJoint(thighs[i]), ankles[i], bend, kAhead);
        body.turns[thighs[i]] = reached.upper;
        body.turns[shins[i]] = reached.lower;
        body.turns[soles[i]] = leaning(turn).turnedAround(kUp, yaw);
        const float bent = turn > 0 ? mix(0.12f, 0.6f, std::max(now.air, soft(0, 0.2f, feet[i].away))) : 1; // on the ground the toes stay flat
        body.turns[toes[i]] = leaning(turn * bent).turnedAround(kUp, yaw);
    }

    // Trunk and head. He looks where he wants to, however far he leans.
    body.turns[Root] = {};
    body.turns[Hips] = hips;
    body.turns[Spine] = trunk(0.65f, mix(hipYaw, chestYaw, 0.33f));
    body.turns[Spine1] = trunk(0.9f, mix(hipYaw, chestYaw, 0.66f));
    body.turns[Spine2] = trunk(1, chestYaw).turnedAround(kRight, -0.8f * kRadians * breath * still);
    body.turns[Head] = leaning(-now.lookUp + 3 * kRadians).turnedAround(kUp, now.lookRight);
    body.turns[Neck] = camera::mix(body.turns[Spine2], body.turns[Head], 0.5f);
    body.turns[HeadPoint] = body.turns[Head];

    // Arms: each one goes with the other side's leg.
    const float swing = mix(24, 42, run) * goes * (1 - 0.6f * now.crouch) * kRadians;
    for (int i = 0; i < 2; ++i) {
        const float way = i == 0 ? -1.0f : 1.0f; // to this side
        const bool isLeft = i == 0;
        const Axes chest = body.turns[Spine2];
        const float swung = way * stepSwing * swing + mix(mix(2, -8, run) * kRadians, 24 * kRadians, now.crouch) - 0.4f * lean;
        const float out = mix(mix(mix(9, 7, goes), 13, run), 18, now.crouch) * kRadians, up = 50 * kRadians * armsUp;
        const float flex = mix(mix(12 + 8 * still, 88, run) + mix(9, 14, run) * goes * way * stepSwing, 62, now.crouch) * kRadians;
        const auto direction = [&](float angle) { // in the plane of the swing: 0 is down, more is ahead
            const Vec3 plane{0, -std::cos(angle), std::sin(angle)};
            return normalized(plane * std::cos(out + up) + kRight * (way * std::sin(out + up)), plane);
        };
        const Vec3 upper = chest.toWorld(direction(swung)), upperFront = chest.toWorld(direction(swung + 90 * kRadians));
        const Vec3 inward = chest.toWorld(kRight * -way);
        const Vec3 lower = normalized(upper * std::cos(flex) + upperFront * std::sin(flex) + inward * mix(0.10f, 0.28f, run), upper);
        const Vec3 lowerFront = upperFront * std::cos(flex) - upper * std::sin(flex);
        const std::size_t arm = isLeft ? LeftArm : RightArm, forearm = isLeft ? LeftForearm : RightForearm, hand = isLeft ? LeftHand : RightHand;
        body.turns[isLeft ? LeftShoulder : RightShoulder] = chest;
        body.turns[arm] = turnBetween(madeWay(arm, forearm), kAhead, upper, upperFront);
        body.turns[forearm] = turnBetween(madeWay(forearm, hand), kAhead, lower, lowerFront);
        for (std::size_t part = hand; part < hand + 4; ++part) // with thumb and fingers
            body.turns[part] = body.turns[forearm];
    }
    return now.down > 0 ? fallen(body, now) : body;
}

namespace {

/// The model looks towards -z, the person towards +z: everything in it is turned around once.
blur::Skin::Bone boneOf(const Axes& turn, const Vec3& place, const Vec3& placeAsMade)
{
    return {turn.right * -1, turn.up, turn.forward * -1, place - turn.toWorld(placeAsMade)};
}

Axes turnOf(const blur::Skin::Bone& bone) { return {bone.right * -1, bone.up, bone.forward * -1}; }

/// Where something is now that was at `asMade` and belongs to this bone.
Vec3 moved(const blur::Skin::Bone& bone, const Vec3& asMade) { return turnOf(bone).toWorld(asMade) + bone.middle; }

} // namespace

Bones bonesOf(const Posture& posture)
{
    Bones bones;
    std::array<Vec3, Count> places;
    for (std::size_t i = 0; i < Count; ++i) { // each one comes after the bone it hangs on
        const std::size_t parent = kJoints[i].parent;
        places[i] = i == Root ? Vec3{} : i == Hips ? posture.hips : places[parent] + posture.turns[parent].toWorld(made(i) - made(parent));
        bones[i] = boneOf(posture.turns[i], places[i], made(i));
    }
    for (const std::size_t belt : {LeftBelt, RightBelt}) {
        const Vec3 back = moved(bones[Spine2], {belt == LeftBelt ? -0.07f : 0.07f, 1.40f, -0.035f});
        bones[belt] = {{}, {}, {}, back};
    }
    return bones;
}

Vec3 neckOf(const Bones& bones) { return moved(bones[Head], made(Head)); }

Bones asPassenger(const Bones& driver, bool mirrored)
{
    Bones bones = driver;
    if (mirrored) {
        const auto other = [](const Vec3& v) { return Vec3{-v.x, v.y, v.z}; };
        for (std::size_t i = 0; i < Count; ++i) {
            const blur::Skin::Bone& bone = driver[kMirrored[i]];
            bones[i] = {other(bone.right) * -1, other(bone.up), other(bone.forward), other(bone.middle)};
        }
    }
    for (const bool isLeft : {true, false}) {
        const std::size_t arm = isLeft ? LeftArm : RightArm, forearm = isLeft ? LeftForearm : RightForearm, hand = isLeft ? LeftHand : RightHand;
        const std::size_t thigh = isLeft ? LeftThigh : RightThigh, shin = isLeft ? LeftShin : RightShin, shoulder = isLeft ? LeftShoulder : RightShoulder;
        const Axes chest = turnOf(bones[Spine2]);
        const Vec3 hip = moved(bones[thigh], made(thigh)), knee = moved(bones[thigh], made(shin)), along = normalized(knee - hip, kAhead);
        const Vec3 above = normalized(kUp - along * dot(kUp, along), kUp);
        const Vec3 from = moved(bones[shoulder], made(arm)), to = mix(hip, knee, 0.55f) + above * 0.10f - along * 0.06f;
        const Vec3 bend = chest.toWorld({isLeft ? -0.75f : 0.75f, -0.35f, -0.55f});
        const Reach reached = reach(arm, forearm, hand, from, to, bend, kAhead * -1);
        bones[arm] = boneOf(reached.upper, from, made(arm));
        bones[forearm] = boneOf(reached.lower, reached.middle, made(forearm));
        // The palm lies on the leg: the back of the hand is up.
        const Vec3 fingers = madeWay(hand, hand + 1), back{isLeft ? -0.32f : 0.32f, 0.80f, 0.50f};
        const Axes turn = turnBetween(fingers, back, along + above * -0.15f, above);
        for (std::size_t part = hand; part < hand + 4; ++part)
            bones[part] = boneOf(turn, reached.end + turn.toWorld(made(part) - made(hand)), made(part));
    }
    return bones;
}

} // namespace camera
