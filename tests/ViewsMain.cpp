// Tries the views without the game: a car on an empty plane, the game's camera 5 m behind it, and a player with a mouse.

#include "FreeCamera.hpp"
#include "Hint.hpp"
#include "Input.hpp"
#include "Keys.hpp"
#include "Settings.hpp"
#include "Views.hpp"
#include "game/Cameras.hpp"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <random>

#undef near // windows.h still has it from the days of 16 bits

using namespace camera;

namespace {

int g_failed = 0;

void check(bool good, const char* what)
{
    std::printf("%s  %s\n", good ? "ok    " : "WRONG ", what);
    if (!good)
        ++g_failed;
}

bool near(float a, float b, float slack = 1e-3f) { return std::abs(a - b) <= slack; }
bool near(const Vec3& a, const Vec3& b, float slack = 1e-3f) { return length(a - b) <= slack; }
float apart(const Axes& a, const Axes& b) { return length(a.right - b.right) + length(a.up - b.up) + length(a.forward - b.forward); }

/// A car that drives somewhere in the world, turned any way, with the game's camera behind it.
Moment momentOf(const Axes& axes = {}, const Vec3& place = {120, 8, -40})
{
    Moment now;
    now.seconds = 1.0f / 60;
    now.playerDrives = true;
    now.car.position = place;
    now.car.axes = axes;
    now.car.velocity = axes.forward * 30;
    now.car.eyes = Vec3{-0.36f, 0.8f, -0.1f};
    now.behind.position = place + axes.toWorld({0, 1.9f, -5});
    now.behind.axes = axes.axesToWorld(looking(0, -6 * kRadians));
    now.behind.fieldOfView = 65 * kRadians;
    now.shown = now.behind;
    return now;
}

Result after(Views& views, const Moment& now, float seconds)
{
    Result result;
    for (float at = 0; at < seconds; at += now.seconds)
        result = views.update(now);
    return result;
}

float freeAlways(const Vec3&, const Vec3&) { return 1; }

void turns()
{
    std::mt19937 numbers(1);
    std::uniform_real_distribution<float> any(-1, 1);
    float worst = 0, worstTurn = 0;
    for (int i = 0; i < 2000; ++i) {
        Quaternion q{any(numbers), any(numbers), any(numbers), any(numbers)};
        const float size = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
        if (size < 0.1f)
            continue;
        q = {q.x / size, q.y / size, q.z / size, q.w / size};
        const Axes axes = axesOf(q);
        worst = std::max(worst, apart(axes, axesOf(quaternionOf(axes))));
        worstTurn = std::max(worstTurn, length(cross(axes.forward, axes.right) - axes.up));
    }
    check(worst < 1e-3f, "every way to stand survives being written down the game's way");
    check(worstTurn < 1e-3f, "right, up and forward stay at right angles, and on their sides");
    check(near(looking(90 * kRadians, 0).forward, {1, 0, 0}), "looking right looks to the right");
    check(near(looking(0, 90 * kRadians).forward, {0, 1, 0}), "looking up looks up");
    check(near(turnedAround({0, 0, 1}, kUp, 90 * kRadians), {1, 0, 0}), "turning around the upright axis goes to the right");
}

void order()
{
    Settings settings;
    settings.remember = false;
    Views views(settings, freeAlways);
    check(views.view() == View::Normal, "it begins with the game's own camera");
    View seen[6];
    for (View& view : seen) {
        views.next();
        view = views.view();
    }
    check(seen[0] == View::Interior && seen[1] == View::Far && seen[2] == View::Normal && seen[3] == View::Close && seen[4] == View::Interior,
          "the key shows interior, far, normal, close, and interior again");
    views.show(View::Normal);
    views.startOver();
    views.next();
    check(views.view() == View::Interior, "in a new race, the first press shows the first view");

    bool all = true;
    for (int i = 0; i < 9; ++i) {
        views.setSettings(settings); // as when somebody saves the ini
        views.next();
        all = all && views.view() == settings.order[(i + 1) % 4];
    }
    check(all, "it shows all of them, also when the settings are read again in between");
    views.show(View::Normal);
    settings.order = {View::Normal, View::Close};
    views.setSettings(settings);
    views.next();
    check(views.view() == View::Close, "every press shows another view, whichever comes first");
}

void holding()
{
    Settings settings;
    Views views(settings, freeAlways);
    const Moment now = momentOf();
    views.look(500, 0, true);
    for (int i = 0; i < 600; ++i) {
        views.look(0, 0, true);
        views.update(now);
    }
    check(views.update(now).pose.axes.forward.x > 0.7f, "while the player holds the button, the view stays where he has turned it");
    check(after(views, now, 1.5f).pose.axes.forward.x > 0.7f && after(views, now, 4).pose.axes.forward.x < 0.05f, "it goes back some time after he has let go");
    views.look(500, 200);
    after(views, now, 0.5f);
    views.lookAhead();
    check(apart(after(views, now, 0.4f).pose.axes, now.shown.axes) < 0.01f, "a click with the wheel looks ahead again at once");
}

void newSettings()
{
    Settings settings;
    Views views(settings, freeAlways);
    const Moment now = momentOf();
    views.show(View::Far);
    const float before = length(after(views, now, 1).pose.position - now.car.position);
    settings.far_.distance = 2.4f;
    settings.order = {View::Far, View::Normal};
    views.setSettings(settings);
    const Result changed = views.update(now);
    check(views.view() == View::Far && length(changed.pose.position - now.car.position) > before * 1.3f, "new settings count at once, and the view stays");
    views.next();
    check(views.view() == View::Normal, "... with the new order");
}

void normal()
{
    Settings settings;
    Views views(settings, freeAlways);
    const Moment now = momentOf(looking(0.7f, 0.1f));
    const Result still = after(views, now, 1);
    check(!still.changed && near(still.pose.position, now.shown.position), "without the mouse, the game's own picture stays untouched");

    views.look(900, 0); // 90 degrees to the right
    const Result right = after(views, now, 0.5f);
    const Vec3 flat = normalized({now.shown.axes.forward.x, 0, now.shown.axes.forward.z}, {});
    check(right.changed && near(dot(right.pose.axes.forward, flat), 0, 0.02f), "the mouse to the right turns the view by a quarter");
    check(dot(right.pose.axes.forward, cross(kUp, flat)) > 0.9f, "... to the right");
    const Vec3 middle = now.car.position + kUp;
    check(near(length(right.pose.position - middle), length(now.shown.position - middle), 0.01f), "the camera keeps its distance on the way around");
    const Vec3 toCar = normalized(middle - right.pose.position, {}), before = normalized(middle - now.shown.position, {});
    check(near(dot(toCar, right.pose.axes.forward), dot(before, now.shown.axes.forward), 0.01f), "the car stays where it was in the picture");

    const Result back = after(views, now, 5);
    check(near(back.pose.position, now.shown.position, 0.02f), "some seconds later the view is back behind the car");
}

void standing()
{
    Settings settings;
    Views views(settings, freeAlways);
    Moment now = momentOf();
    now.car.velocity = {};
    views.look(900, 0);
    const Result result = after(views, now, 6);
    check(result.pose.axes.forward.x > 0.9f, "in a standing car the view stays where the player has turned it");
}

void limits()
{
    Settings settings;
    settings.mouse.returnAfter = 0;
    Views views(settings, freeAlways);
    const Moment now = momentOf();
    views.look(0, -5000); // far down: the camera goes up
    check(after(views, now, 1).pose.position.y - now.car.position.y < 6.5f, "the camera doesn't go over the car's head");
    check(after(views, now, 1).pose.axes.up.y > 0, "... and the picture isn't upside down");
    views.look(0, 9000); // far up: the camera goes down
    check(after(views, now, 1).pose.position.y - now.car.position.y > 0.5f, "the camera doesn't go into the ground");
}

void farAndClose()
{
    Settings settings;
    Views views(settings, freeAlways);
    const Moment now = momentOf(looking(-2.1f, 0));
    const Vec3 middle = now.car.position + kUp;
    const float usual = length(now.behind.position - middle);
    views.show(View::Far);
    const float distance = length(after(views, now, 1).pose.position - middle);
    check(distance > 1.5f * usual && distance < 1.8f * usual, "far is about 1.6 times as far away");
    views.show(View::Close);
    const float closer = length(after(views, now, 1).pose.position - middle);
    check(closer > 0.65f * usual && closer < 0.85f * usual, "close is about 0.7 times as far away");
    check(views.update(now).tailHidden && !views.update(now).inside, "there the car's tail may be out of the picture");

    views.show(View::Far);
    Vec3 last = after(views, now, 1.0f / 60).pose.position;
    float jump = 0;
    for (int i = 0; i < 60; ++i) {
        const Vec3 place = views.update(now).pose.position;
        jump = std::max(jump, length(place - last));
        last = place;
    }
    check(jump < 0.6f, "from close to far the camera glides");

    views.move(0, 200, 5);
    check(views.own().far_ && views.own().far_->distance < settings.far_.distance && views.own().far_->height > settings.far_.height,
          "holding the key, the mouse brings the camera closer and the wheel lifts it");
    check(!views.own().close && !views.own().interior, "... of this view only");
    views.moveBack();
    check(!views.own().far_ && near(length(after(views, now, 1).pose.position - middle), distance, 0.01f), "the right button undoes that");
}

void walls()
{
    Settings settings;
    float open = 1;
    Views views(settings, [&open](const Vec3&, const Vec3&) { return open; });
    const Moment now = momentOf();
    const Vec3 middle = now.car.position + kUp;
    const auto behind = [&](const Result& result) { return -now.car.axes.toLocal(result.pose.position - middle).z; };
    const auto above = [&](const Result& result) { return result.pose.position.y - middle.y; };
    views.show(View::Far);
    const Result usual = after(views, now, 1);
    open = 0.5f;
    const Result wall = views.update(now);
    check(near(behind(wall), behind(usual) / 2, 0.01f), "a wall brings the camera in at once");
    open = 0;
    check(above(views.update(now)) > 0.6f, "when there is hardly any room, it looks over the roof");
    open = 1;
    check(behind(views.update(now)) < behind(usual) * 0.4f, "behind the wall it goes back out slowly");
    check(near(after(views, now, 1).pose.position, usual.pose.position, 0.01f), "... and all the way");
}

void key()
{
    Key key;
    key.press(1000);
    key.release(1080);
    Key::News news = key.take(1100);
    check(news.presses == 1 && !news.held && !news.letGo, "a press that begins and ends between two pictures counts");
    check(key.take(1200).presses == 0, "... once");

    key.press(2000);
    check(!key.take(2200).held && key.take(2400).held && key.take(5000).held, "a key that stays down is held");
    key.release(5100);
    news = key.take(5110);
    check(news.presses == 0 && news.letGo && !news.held, "letting it go is no press");

    key.press(6000);
    key.take(6010);
    key.release(6050);
    key.press(6200);
    key.release(6260);
    check(key.take(6300).presses == 2, "two quick ones are two");

    key.press(7000);
    key.forget();
    key.release(7050);
    news = key.take(7100);
    check(news.presses == 0 && !news.letGo, "what another window has seen doesn't count");

    constexpr Key::Time kLast = 0xFFFFFFFF;
    key.press(kLast - 40);
    check(!key.take(20).held, "the clock of Windows may begin again");
    key.release(60);
    check(key.take(70).presses == 1, "... in the middle of a press");
    key.press(8000);
    check(!key.take(7990).held, "a message may be a little ahead of the clock");
}

/// A driver who sits somewhere, with every bone turned a little, and what is left of him.
void driver()
{
    using Bones = std::array<blur::Skin::Bone, 32>;
    std::mt19937 numbers(3);
    std::uniform_real_distribution<float> little(-0.3f, 0.3f);
    Bones sitting;
    for (blur::Skin::Bone& bone : sitting) {
        const Axes axes = looking(kPi + little(numbers), little(numbers));
        bone = {axes.right, axes.up, axes.forward, {0.4f + little(numbers) * 0.1f, -0.7f, little(numbers)}};
    }
    const auto left = [&sitting](unsigned parts) {
        Bones bones = sitting;
        blur::hide({32, 32, bones.data()}, parts);
        return bones;
    };
    const auto isGone = [](const blur::Skin::Bone& bone) { return length(bone.right) + length(bone.up) + length(bone.forward) == 0; };
    const auto isGoneIn = [&](const Bones& bones, std::initializer_list<int> gone) {
        for (int i = 0; i < 32; ++i)
            if (isGone(bones[i]) != (std::ranges::find(gone, i) != gone.end()))
                return false;
        return true;
    };
    const auto place = [](const blur::Skin::Bone& bone, const Vec3& made) { return bone.right * made.x + bone.up * made.y + bone.forward * made.z + bone.middle; };

    check(isGoneIn(left(0), {}), "of the driver nothing is missing");
    const Bones headless = left(blur::kHead);
    check(isGoneIn(headless, {15, 16}) && near(headless[15].middle, place(sitting[12], {0, 1.433f, -0.052f})), "without his head, all of it is in his collar");
    check(isGoneIn(left(blur::kArms), {17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28}), "his arms can be left out");
    const Bones armsOnly = left(blur::kHead | blur::kBody);
    check(isGoneIn(armsOnly, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 29, 30, 31}), "or everything but his arms");
    const Vec3 one = armsOnly[13].middle, other = armsOnly[14].middle, line = normalized(other - one, {});
    float away = 0;
    for (const blur::Skin::Bone& bone : armsOnly)
        if (isGone(bone))
            away = std::max(away, length(cross(bone.middle - one, line)));
    check(away < 1e-4f && length(other - one) > 0.2f, "... with all the rest on one line, so that nothing of it can be seen");

    Bones others = sitting;
    blur::hide({23, 23, others.data()}, blur::kHead | blur::kArms | blur::kBody);
    check(isGoneIn(others, {}), "other figures stay whole");
}

void interior()
{
    Settings settings;
    Views views(settings, freeAlways);
    const Moment now = momentOf(looking(1.2f, 0.2f));
    views.show(View::Interior);
    const Result first = views.update(now);
    check(first.cut && first.inside && first.changed, "into the car it cuts");
    check(near(now.car.axes.toLocal(first.pose.position - now.car.position), *now.car.eyes), "the camera is where the driver's eyes are");
    check(apart(first.pose.axes, now.car.axes) < 1e-3f, "it looks ahead");
    check(near(first.pose.fieldOfView, 70 * kRadians), "it has a field of view of its own");

    views.look(-600, 100);
    const Vec3 left = now.car.axes.toLocal(after(views, now, 0.5f).pose.axes.forward);
    check(left.x < -0.8f && left.y > 0.1f, "the mouse to the left and ahead looks left and up");
    views.look(-9000, 0);
    check(now.car.axes.toLocal(after(views, now, 0.5f).pose.axes.forward).z > -0.9f, "the driver can't turn his head all the way round");

    after(views, now, 6);
    Moment back = now;
    back.stickAhead = -1;
    const Result behind = views.update(back);
    check(behind.cut && !behind.inside && !behind.changed, "the key for looking back shows what the game shows then");
    const Result again = views.update(now);
    check(again.cut && again.inside, "... and let go, the driver's eyes again");
    Moment window = now;
    window.stickRight = 1;
    check(now.car.axes.toLocal(after(views, window, 1).pose.axes.forward).x > 0.95f, "the controller's stick to the right looks out of the window");

    const auto moved = [&] { return now.car.axes.toLocal(after(views, now, 1).pose.position - now.car.position) - *now.car.eyes; };
    views.move(50, -100, 2);
    check(near(moved(), {0.1f, 0.04f, -0.2f}), "holding the key, the mouse moves the driver's head");
    views.setCar({}, {});
    check(near(moved(), {}), "... in this car only");
    views.setCar({}, {.interior = Vec3{0, 0.05f, 0.1f}});
    check(near(moved(), {0, 0.05f, 0.1f}), "a car can bring its own place for the driver's head");
    views.move(0, 50, 0);
    check(near(moved(), {0, 0.05f, 0.2f}), "from there the player moves it on");
    views.moveBack();
    check(near(moved(), {0, 0.05f, 0.1f}), "... and the right button goes back there");
    views.setCar({.interior = Vec3{0.2f, 0, 0}}, {.interior = Vec3{0, 0.05f, 0.1f}});
    check(near(moved(), {0.2f, 0, 0}), "what the player wants comes first");

    Moment scene = now;
    scene.playerDrives = false;
    const Result game = views.update(scene);
    check(!game.changed && game.cut && !game.inside, "in the game's own scenes its camera is back");
    Moment empty = now;
    empty.car.eyes.reset();
    check(!after(views, empty, 0.1f).inside, "a car without a driver's seat shows the normal view");
}

void bonnet()
{
    Settings settings;
    Views views(settings, freeAlways);
    Moment now = momentOf(looking(0.4f, 0));
    now.onBonnet = true;
    now.shown.position = now.car.position + now.car.axes.toWorld({0, 0.85f, 1.6f});
    now.shown.axes = now.car.axes;
    check(!after(views, now, 0.5f).changed, "the camera on the bonnet stays the game's own");
    views.look(300, 0);
    const Result result = after(views, now, 0.5f);
    check(near(result.pose.position, now.shown.position) && now.car.axes.toLocal(result.pose.axes.forward).x > 0.4f, "there the mouse turns the head and doesn't move it");
}

/// The free camera with a car that drives on, for so many seconds.
Pose flown(FreeCamera& camera, Car& car, const FreeCamera::Flight& flight, float seconds, float speed = 8)
{
    constexpr float kStep = 1.0f / 60;
    Pose pose;
    FreeCamera::Flight step = flight;
    for (float at = 0; at < seconds; at += kStep) {
        car.position = car.position + car.velocity * kStep;
        pose = camera.update(kStep, step, speed, {}, car);
        step.right = step.ahead = step.closer = 0; // steps of the mouse come once, keys stay down
    }
    return pose;
}

void freeOutside()
{
    const Moment now = momentOf(looking(0.6f, 0.1f));
    Car car = now.car;
    FreeCamera camera;
    camera.begin(now.shown, car);
    const Pose first = flown(camera, car, {}, 1.0f / 60);
    check(!camera.isCarried() && near(first.position, now.shown.position, 0.6f) && apart(first.axes, now.shown.axes) < 0.01f, "the free camera begins where the player was looking from");
    const Pose stopped = flown(camera, car, {}, 3), later = flown(camera, car, {}, 1);
    check(near(stopped.position, later.position, 0.01f) && length(stopped.position - now.shown.position) < 12, "the car drives away, and the camera comes to a stop");
    check(length(car.position - later.position) > 100, "... it stands in the world");

    const Pose ahead = flown(camera, car, {.way = {0, 0, 1}}, 2);
    const Vec3 way = ahead.position - later.position;
    check(length(way) > 14 && length(way) < 16.5f && dot(normalized(way, {}), later.axes.forward) > 0.999f, "a key flies it where it looks, 8 metres per second");
    flown(camera, car, {}, 1);
    const Pose before = flown(camera, car, {}, 0.01f), fast = flown(camera, car, {.way = {0, 0, 1}, .fast = true}, 2);
    check(length(fast.position - before.position) > 56, "with the key for that it is four times as fast");
    flown(camera, car, {.right = 900, .ahead = -300}, 1);
    const Pose looks = flown(camera, car, {}, 0.01f), up = flown(camera, car, {.way = {0, 1, 0}}, 1);
    check(near(std::atan2(looks.axes.forward.x, looks.axes.forward.z), 0.6f + 90 * kRadians, 0.01f), "the mouse turns it");
    check(near(up.position.x, looks.position.x, 0.01f) && up.position.y - looks.position.y > 6, "up is up, wherever it looks");
    const Pose top = flown(camera, car, {.ahead = 5000}, 1);
    check(top.axes.up.y > 0 && top.axes.forward.y > 0.99f, "it doesn't turn over");
}

void freeInCar()
{
    Moment now = momentOf(looking(-1.1f, 0.15f));
    Car car = now.car;
    FreeCamera camera;
    const Pose eyes{car.position + car.axes.toWorld(*car.eyes), car.axes, 70 * kRadians};
    camera.begin(eyes, car);
    const auto inCar = [&car](const Pose& pose) { return car.axes.toLocal(pose.position - car.position); };
    Pose pose = flown(camera, car, {}, 2);
    check(camera.isCarried() && near(inCar(pose), *car.eyes, 0.001f) && apart(pose.axes, car.axes) < 0.001f, "in the car the free camera goes along with it");
    car.axes = car.axes.turnedAround(kUp, 0.5f);
    pose = flown(camera, car, {}, 0.02f);
    check(near(inCar(pose), *car.eyes, 0.001f) && apart(pose.axes, car.axes) < 0.001f, "... also around a corner");
    pose = flown(camera, car, {.way = {1, 0, 0}}, 0.6f);
    check(camera.isCarried() && inCar(pose).x > car.eyes->x + 0.4f && inCar(pose).x < car.eyes->x + 0.8f, "between the seats it flies slowly");

    car.velocity = car.axes.forward * 40;
    Vec3 last = pose.position;
    float jump = 0;
    for (int i = 0; i < 240 && camera.isCarried(); ++i) {
        const Vec3 before = car.position;
        pose = flown(camera, car, {.way = {0, 1, 0}}, 1.0f / 60);
        jump = std::max(jump, length(pose.position - last) - length(car.position - before));
        last = pose.position;
    }
    check(!camera.isCarried() && jump < 0.05f, "it leaves through the roof without a jump");
    flown(camera, car, {}, 3);
    check(length(car.position - flown(camera, car, {}, 0.02f).position) > 80, "... and lets the car drive on");
    const Pose upright = flown(camera, car, {}, 0.02f);
    check(near(upright.axes.right.y, 0, 0.001f), "outside it stands upright");

    car.velocity = {};
    car.position = upright.position - car.axes.toWorld(*car.eyes); // as if it had flown into it
    flown(camera, car, {}, 0.05f);
    check(camera.isCarried(), "a car that stands still takes it along again");
    camera.begin(now.behind, car);
    car.velocity = car.axes.forward * 40;
    car.position = now.behind.position - car.axes.toWorld(*car.eyes);
    flown(camera, car, {}, 0.5f);
    camera.begin({car.position + Vec3{30, 5, 0}, {}, 1}, Car{});
    car.position = Vec3{} + car.position;
    check(!camera.isCarried(), "a car without a driver has no inside");
}

void freeZoom()
{
    const Moment now = momentOf();
    Car car = now.car;
    FreeCamera camera;
    camera.begin(now.shown, car);
    const float usual = flown(camera, car, {}, 0.1f).fieldOfView;
    const float closer = flown(camera, car, {.closer = 5}, 1).fieldOfView;
    check(near(usual, now.shown.fieldOfView) && closer < usual * 0.65f, "the wheel brings things closer");
    const Vec3 from = flown(camera, car, {}, 0.02f).axes.forward, to = flown(camera, car, {.right = 100}, 0.5f).axes.forward;
    check(std::acos(std::clamp(dot(from, to), -1.0f, 1.0f)) < 7 * kRadians, "... and then the mouse turns less");
    check(near(flown(camera, car, {.asBefore = true}, 1).fieldOfView, usual, 0.01f), "a click with it goes back");
    check(flown(camera, car, {.closer = -100}, 2).fieldOfView < 115 * kRadians, "it doesn't get wider than a lens can");
}

void freeKeys()
{
    Settings settings;
    Input input;
    input.setKeys(settings);
    const auto place = [](int code) { return MapVirtualKeyW(code, MAPVK_VK_TO_VSC); }; // letters have the same number in DirectInput
    constexpr std::size_t kArrowUp = 0xC8, kLeftShift = 0x2A;
    std::array<unsigned char, 256> keys{};
    const auto press = [&] {
        keys.fill(0);
        keys[place('W')] = keys[place('H')] = keys[place('C')] = keys[kArrowUp] = keys[kLeftShift] = 0x80;
    };
    press();
    input.hideKeys(keys.data(), keys.size());
    check(keys[place('W')] != 0 && keys[kLeftShift] != 0, "while somebody drives, the game gets all keys");
    keys.fill(0);
    input.hideKeys(keys.data(), keys.size());
    input.setFlying(true);
    press();
    input.hideKeys(keys.data(), keys.size());
    check(keys[place('W')] == 0 && keys[place('H')] == 0 && keys[kLeftShift] == 0, "the free camera keeps its own to itself");
    check(keys[kArrowUp] != 0 && keys[place('C')] != 0, "... and the others still drive the car");
    input.setFlying(false);
    press();
    input.hideKeys(keys.data(), keys.size());
    check(keys[place('W')] == 0, "a key that is still down at the end doesn't reach the car");
    keys.fill(0);
    input.hideKeys(keys.data(), keys.size());
    press();
    input.hideKeys(keys.data(), keys.size());
    check(keys[place('W')] != 0, "... until it has come up");

    settings.free.keys = {keyCode("up"), keyCode("down"), keyCode("left"), keyCode("right"), keyCode("pageup"), keyCode("pagedown")};
    input.setKeys(settings);
    input.setFlying(true);
    press();
    input.hideKeys(keys.data(), keys.size());
    check(keys[kArrowUp] == 0 && keys[place('W')] != 0, "other keys can be chosen, the arrows, too");

    bool all = true;
    for (int code = 1; code < 256; ++code)
        if (const std::string name = keyName(code); name != "?")
            all = all && !name.empty() && (std::isupper(static_cast<unsigned char>(name[0])) != 0 || std::isdigit(static_cast<unsigned char>(name[0])) != 0);
    check(all && keyName('W') == "W" && keyName(keyCode("shift")) == "Shift" && keyName(keyCode("F7")) == "F7" && keyName(keyCode("numpad3")) == "Num 3", "keys have names one can read");
}

/// The panel. With a folder it can be looked at there, too.
void panel(const char* folder)
{
    using Mouse = Hint::Mouse;
    const Hint hint{"Free camera",
                    {{{{"W"}, {"A"}, {"S"}, {"D"}}, "fly"},
                     {{{"E"}, {"Q"}}, "up, down"},
                     {{{"Shift"}}, "faster"},
                     {{{"Alt"}, {"", Mouse::Wheel}}, "fly speed: 8.0 m/s"},
                     {{{"", Mouse::Right}}, "look around"},
                     {{{"", Mouse::Right}, {"", Mouse::Wheel}}, "zoom"},
                     {{{"H"}}, "HUD off, on"},
                     {{{"C"}}, "back to the car"}}};
    const auto began = std::chrono::steady_clock::now();
    const Drawing drawing = draw(hint, 1), larger = draw(hint, 2);
    const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began).count();
    check(drawing.width > 300 && drawing.width < 600 && drawing.height > 200 && drawing.height < 400, "the panel is as large as it should be");
    check(std::abs(larger.width - 2 * drawing.width) < 40 && std::abs(larger.height - 2 * drawing.height) < 4, "... on every screen");
    check(took < 400, "drawing it takes no time");
    bool sound = drawing.pixels.size() == static_cast<std::size_t>(drawing.width) * drawing.height;
    int bright = 0;
    for (const std::uint32_t pixel : drawing.pixels) {
        const std::uint32_t solid = pixel >> 24;
        sound = sound && (pixel >> 16 & 255) <= solid && (pixel >> 8 & 255) <= solid && (pixel & 255) <= solid;
        bright += (pixel >> 8 & 255) > 200;
    }
    check(sound && bright > 1500, "its colours are ready for Direct3D, and there are letters on it");
    if (folder == nullptr)
        return;
    for (const Drawing* one : {&drawing, &larger}) {
        // Raw pixels with a line in front that says how many.
        std::ofstream file(std::filesystem::path(folder) / std::format("panel {}.raw", one->height), std::ios::binary);
        file << one->width << " " << one->height << "\n";
        file.write(reinterpret_cast<const char*>(one->pixels.data()), static_cast<std::streamsize>(one->pixels.size() * 4));
    }
}

void olderFile()
{
    const std::string complete = "; Settings\n[Views]\nKey=C\n\n[Free]\n; It flies.\nKeys=W, S, A, D, E, Q\n; So fast.\nSpeed=8.0\n\n; About all cars.\n\n[Far]\nDistance=1.6\n\n; ---- The cars.\n";
    const std::string old = "[views]\r\nKey=X\r\n\r\n[Far]\r\nDistance=2\r\n\r\n; ---- The cars.\r\n\r\n[Car 7]\r\nName=a\r\n";
    const std::string now = withMissingSections(old, complete);
    check(now == "[views]\r\nKey=X\r\n\r\n[Far]\r\nDistance=2\r\n\r\n[Free]\r\n; It flies.\r\nKeys=W, S, A, D, E, Q\r\n; So fast.\r\nSpeed=8.0\r\n\r\n; ---- The cars.\r\n\r\n[Car 7]\r\nName=a\r\n",
          "a file from an older version gets what is new, and the rest of it stays");
    check(withMissingSections(now, complete) == now, "... once");
    check(withMissingSections("[Views]\nKey=X", complete) == "[Views]\nKey=X\n\n[Free]\n; It flies.\nKeys=W, S, A, D, E, Q\n; So fast.\nSpeed=8.0\n\n[Far]\nDistance=1.6\n\n", "a short one, too");
    check(withMissingSections("[Free]\n[Views]\n[Far]\n[Car 1]\nFar=1 0\n", complete) == "[Free]\n[Views]\n[Far]\n[Car 1]\nFar=1 0\n", "what somebody has emptied stays empty");
    const std::string wide("[\0V\0", 4);
    check(withMissingSections(wide, complete) == wide, "a file with two bytes for each letter is left alone");
}

void files()
{
    const std::filesystem::path plugin = std::filesystem::temp_directory_path() / "BlurAdvancedCameraTest.asi";
    const std::filesystem::path ini = std::filesystem::path(plugin).replace_extension(".ini");
    std::ofstream(ini) << "[Views]\nKey=F9\nOrder=far, Interior, nonsense, far\nLast=interior\n[Mouse]\nButton=MOUSE4\nSensitivity=2.5\nReturnAfter=abc\n"
                          "[Interior]\nHead=1\nBody=0\n[Car 42]\nInterior=0.1 -0.05 0.2\nAddOnFar=1.3 0.4\nFar=nan 1\n";
    SettingsFile file(plugin);
    Settings settings = file.load();
    check(settings.key == 0x78, "the key is read");
    check(settings.order == std::vector{View::Far, View::Interior} && settings.last == View::Interior, "the order is read, without what isn't a view");
    check(near(settings.mouse.sensitivity, 2.5f) && near(settings.mouse.returnAfter, 2), "numbers are read, and nonsense keeps the default");
    check(settings.mouse.button == 5 && Settings{}.mouse.button == 2, "the button of the mouse is read; otherwise it is the right one");
    check(settings.interior.showsHead && settings.interior.showsArms && !settings.interior.showsBody, "what is shown of the driver is read");
    check(!file.hasChanged(), "nobody has touched the file since");
    std::filesystem::last_write_time(ini, std::filesystem::last_write_time(ini) + std::chrono::seconds(2));
    check(file.hasChanged() && !file.hasChanged(), "a change of the file is noticed, once");
    SettingsFile::Car car = file.loadCar(42);
    check(car.own.interior && near(*car.own.interior, {0.1f, -0.05f, 0.2f}) && !car.own.far_, "the places in a car are read, without what isn't a number");
    check(car.addOn.far_ && near(car.addOn.far_->distance, 1.3f) && !car.addOn.interior, "... and those that came with it");
    file.saveCar(1824408423, "chiron", View::Interior, {.interior = Vec3{0.01f, 0.02f, -0.03f}});
    file.saveCar(1824408423, "chiron", View::Close, {.close = Settings::Behind{0.5f, 0.25f}});
    car = file.loadCar(1824408423);
    check(car.own.interior && near(*car.own.interior, {0.01f, 0.02f, -0.03f}) && car.own.close && near(car.own.close->distance, 0.5f), "moved cameras are saved");
    const auto textOf = [&ini] {
        std::ifstream stream(ini);
        return std::string(std::istreambuf_iterator<char>(stream), {});
    };
    check(textOf().find("Name=chiron") != std::string::npos, "... with the name of the car");
    file.saveCar(1824408423, "chiron", View::Interior, {});
    file.saveCar(1824408423, "chiron", View::Close, {});
    check(textOf().find("1824408423") == std::string::npos, "back where they were, nothing of the car is left in the file");
    file.saveCar(42, "other", View::Interior, {});
    check(file.loadCar(42).addOn.far_ && !file.loadCar(42).own.interior, "... but what came with a car stays");
    file.saveLast(View::Far);
    settings = file.load();
    check(settings.last == View::Far, "the last view is saved");
    file.create("[Views]\nKey=X\n");
    check(file.load().key != 'X', "settings that are there stay");
    settings = file.load();
    check(settings.free.keys == Settings{}.free.keys && settings.free.fast == 0x10 && near(settings.free.speed, 8) && settings.free.hint, "the free camera has its keys");
    file.create("[Free]\nKeys=UP, DOWN, LEFT, RIGHT, PAGEUP, PAGEDOWN\nFast=ctrl\nSpeed=12.5\nHud=F6\nHint=0\n");
    settings = file.load();
    check(settings.free.keys == std::array{0x26, 0x28, 0x25, 0x27, 0x21, 0x22} && settings.free.fast == 0x11 && settings.free.hud == 0x75, "... or others");
    check(near(settings.free.speed, 12.5f) && !settings.free.hint, "... and how fast it is");
    file.saveSpeed(20.04f);
    check(near(file.load().free.speed, 20), "how fast it was is saved");
    std::filesystem::remove(ini);
    settings = file.load();
    check(settings.key == 'C' && settings.order.size() == 4 && near(settings.far_.distance, 1.6f), "without the file everything has its default");
    file.create("[Views]\nKey=X\n");
    check(file.load().key == 'X', "when there are none, the plugin writes some");
    std::filesystem::remove(ini);
}

} // namespace

int main(int count, char** words)
{
    turns();
    order();
    holding();
    newSettings();
    normal();
    standing();
    limits();
    farAndClose();
    walls();
    key();
    driver();
    interior();
    bonnet();
    freeOutside();
    freeInCar();
    freeZoom();
    freeKeys();
    panel(count > 1 ? words[1] : nullptr);
    olderFile();
    files();
    std::printf(g_failed == 0 ? "\nEverything works.\n" : "\n%d things are wrong.\n", g_failed);
    return g_failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
