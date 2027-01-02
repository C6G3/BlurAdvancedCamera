// Tries the views without the game: a car on an empty plane, the game's camera 5 m behind it, and a player with a mouse.

#include "Body.hpp"
#include "FreeCamera.hpp"
#include "Hint.hpp"
#include "Input.hpp"
#include "Keys.hpp"
#include "Letters.hpp"
#include "Mark.hpp"
#include "Others.hpp"
#include "Settings.hpp"
#include "Talk.hpp"
#include "Views.hpp"
#include "Figures.hpp"
#include "Walker.hpp"
#include "game/Cameras.hpp"
#include "game/Map.hpp"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
#include <optional>
#include <random>
#include <span>
#include <tuple>
#include <utility>

#undef near // windows.h still has these from the days of 16 bits
#undef far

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
        views.setSettings(settings); // as when somebody saves the file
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

    const std::vector<View> usual = Settings{}.order;
    check(nextOf(Nearness::Eyes, usual) == Nearness::Far && nextOf(Nearness::Far, usual) == Nearness::Close && nextOf(Nearness::Close, usual) == Nearness::Eyes,
          "on foot the camera goes through the same order as in the car");
    const std::vector other{View::Close, View::Normal, View::Interior};
    check(nearnessesIn(other) == std::vector{Nearness::Close, Nearness::Eyes, Nearness::Far} && nextOf(Nearness::Far, other) == Nearness::Close,
          "... also through one of the player's own, and none of the three is missing");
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
    input.setKeysFor(Input::For::FreeCamera);
    press();
    input.hideKeys(keys.data(), keys.size());
    check(keys[place('W')] == 0 && keys[place('H')] == 0 && keys[kLeftShift] == 0, "the free camera keeps its own to itself");
    check(keys[kArrowUp] != 0 && keys[place('C')] != 0, "... and the others still drive the car");
    input.setKeysFor(Input::For::Car);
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
    input.setKeysFor(Input::For::FreeCamera);
    press();
    input.hideKeys(keys.data(), keys.size());
    check(keys[kArrowUp] == 0 && keys[place('W')] != 0, "other keys can be chosen, the arrows, too");
    input.setKeysFor(Input::For::Game);
    keys.fill(0);
    input.hideKeys(keys.data(), keys.size());
    keys[place('F')] = keys[place('W')] = 0x80;
    input.hideKeys(keys.data(), keys.size());
    check(keys[place('F')] != 0 && keys[place('W')] != 0, "in a menu the game gets everything");
    keys.fill(0);
    input.hideKeys(keys.data(), keys.size());
    input.setKeysFor(Input::For::Car);
    keys[place('F')] = keys[place('W')] = 0x80;
    input.hideKeys(keys.data(), keys.size());
    check(keys[place('F')] == 0 && keys[place('W')] != 0, "while somebody drives, only the key for getting out isn't the game's");
    keys.fill(0);
    input.hideKeys(keys.data(), keys.size());
    input.setKeysFor(Input::For::Foot);
    keys[place('A')] = keys[place(' ')] = keys[kArrowUp] = 0x80;
    input.hideKeys(keys.data(), keys.size());
    check(keys[place('A')] == 0 && keys[place(' ')] == 0 && keys[kArrowUp] != 0, "who walks keeps the keys for that");
    const auto tabGetsThrough = [&](Input::For who) {
        keys.fill(0);
        input.hideKeys(keys.data(), keys.size());
        input.setKeysFor(who);
        keys[place(VK_TAB)] = 0x80;
        input.hideKeys(keys.data(), keys.size());
        return keys[place(VK_TAB)] != 0;
    };
    check(tabGetsThrough(Input::For::Car) && tabGetsThrough(Input::For::Passenger), "in his own car he looks back with Tab, as always");
    check(!tabGetsThrough(Input::For::Foot) && !tabGetsThrough(Input::For::OtherCar), "... on foot and in another car it brings him home");

    bool all = true;
    for (int code = 1; code < 256; ++code)
        if (const std::string name = keyName(code); name != "?")
            all = all && !name.empty() && (std::isupper(static_cast<unsigned char>(name[0])) != 0 || std::isdigit(static_cast<unsigned char>(name[0])) != 0);
    check(all && keyName('W') == "W" && keyName(keyCode("shift")) == "Shift" && keyName(keyCode("F7")) == "F7" && keyName(keyCode("numpad3")) == "Num 3", "keys have names one can read");
}

/// A world of boxes: a floor, a wall across the way 5 m ahead, a kerb of 20 cm on the left, and a drop of 3 m on the right.
Contact feel(const Vec3& from, const Vec3& to)
{
    struct Block {
        Vec3 least, most;
    };
    static const Block kWorld[] = {{{-50, -1, -50}, {6, 0, 50}}, {{-3, 0, 5}, {3, 4, 6}}, {{-9, 0, -50}, {-4, 0.2f, 50}}, {{6, -4, -50}, {50, -3, 50}}};
    Contact nearest;
    const float start[] = {from.x, from.y, from.z}, end[] = {to.x, to.y, to.z};
    for (const Block& block : kWorld) {
        const float least[] = {block.least.x, block.least.y, block.least.z}, most[] = {block.most.x, block.most.y, block.most.z};
        float in = 0, out = 1;
        int side = -1;
        bool misses = false;
        for (int i = 0; i < 3 && !misses; ++i) {
            const float way = end[i] - start[i];
            if (std::abs(way) < 1e-9f) {
                misses = start[i] < least[i] || start[i] > most[i];
                continue;
            }
            const float a = ((way > 0 ? least[i] : most[i]) - start[i]) / way, b = ((way > 0 ? most[i] : least[i]) - start[i]) / way;
            if (a > in) {
                in = a;
                side = i;
            }
            out = std::min(out, b);
        }
        if (misses || side < 0 || in > out || in >= nearest.free)
            continue;
        nearest.free = in;
        float normal[3] = {};
        normal[side] = end[side] > start[side] ? -1.0f : 1.0f;
        nearest.normal = {normal[0], normal[1], normal[2]};
    }
    return nearest;
}

/// Where something is on a body whose bones are like this. `asMade` is seen from the person, as he was made.
Vec3 onBody(const Bones& bones, std::size_t part, const Vec3& asMade)
{
    const blur::Skin::Bone& one = bones[part];
    return one.right * -asMade.x + one.up * asMade.y + one.forward * -asMade.z + one.middle;
}

void onFoot()
{
    Settings settings;
    Walker walker(feel, freeAlways);
    const auto walk = [&](Walker::Wish wish, float seconds, std::span<const Car> cars = {}) {
        float highest = -100;
        for (float at = 0; at < seconds; at += 1.0f / 60) {
            walker.update(1.0f / 60, wish, settings.foot, settings.mouse, cars);
            wish.lookRight = wish.lookUp = 0; // steps of the mouse come once
            wish.jumps = false;
            highest = std::max(highest, walker.place().y);
        }
        return highest;
    };
    walker.begin({0, 0.3f, 0}, {0, 0, 1});
    walk({}, 0.5f);
    check(near(walker.place(), {0, 0, 0}, 0.01f) && walker.posture().hips.y > 0.8f, "who gets out stands on the ground");
    walk({.ahead = 1}, 1.5f);
    check(near(walker.place().z, 2.85f, 0.25f) && near(walker.place().x, 0, 0.01f), "W walks ahead, 2 metres per second");
    walk({.ahead = 1}, 3);
    check(near(walker.place().z, 5 - 0.3f, 0.03f), "a wall stops him");
    walk({.right = 1, .ahead = 1}, 1);
    check(walker.place().x > 1 && near(walker.place().z, 4.7f, 0.05f), "... and along it he goes on");

    walker.begin({-3, 0, 0}, {-1, 0, 0});
    const float kerb = walk({.ahead = 1}, 1.5f);
    check(near(kerb, 0.2f, 0.02f) && walker.place().x < -5, "a kerb he just steps up");
    walk({.lookRight = 1800}, 0.3f);
    walk({.ahead = 1}, 2);
    check(near(walker.place().y, 0, 0.02f) && walker.place().x > -4, "... and down again, after he has turned around");

    walker.begin({0, 0, 0}, {0, 0, -1});
    const float jump = walk({.jumps = true}, 1);
    check(jump > 0.5f && jump < 0.7f && near(walker.place().y, 0, 0.01f), "Space jumps, half a metre");
    walk({.ahead = 1, .sprints = true}, 2);
    check(walker.place().z < -10.5f && walker.place().z > -13, "Shift runs");
    walk({.ahead = 1, .crouches = true}, 1);
    const Vec3 crouched = walker.camera().position;
    check(walker.posture().hips.y < 0.65f && crouched.y < 1.7f, "Ctrl crouches, and the camera comes down with him");

    walker.begin({5, 0, 0}, {1, 0, 0});
    walk({.ahead = 1}, 0.9f);
    check(walker.place().y < -0.2f && walker.place().y > -3, "behind an edge he falls");
    walk({}, 1.5f);
    check(near(walker.place().y, -3, 0.01f) && !walker.isLost(), "... and lands");
    Walker nowhere([](const Vec3&, const Vec3&) { return Contact{}; }, freeAlways);
    nowhere.begin({}, {0, 0, 1});
    for (int i = 0; i < 300; ++i)
        nowhere.update(1.0f / 60, {}, settings.foot, settings.mouse, {});
    check(nowhere.isLost(), "who falls out of the world is lost");

    // A car comes from the right at 20 metres per second.
    walker.begin({0, 0, 0}, {0, 0, 1});
    Car car;
    car.axes = {{0, 0, 1}, kUp, {-1, 0, 0}};
    car.velocity = {-20, 0, 0};
    car.position = {6, 0.5f, 0.3f};
    float flew = 0, lowest = 1;
    bool isInside = false;
    const auto headOf = [&] { return onBody(bonesOf(walker.posture()), bone::Head, {0, 1.6f, 0.08f}); };
    for (int i = 0; i < 120; ++i) {
        car.position = car.position + car.velocity * (1.0f / 60);
        walker.update(1.0f / 60, {.ahead = 1}, settings.foot, settings.mouse, {&car, 1});
        flew = std::max(flew, walker.place().y);
        lowest = std::min(lowest, headOf().y);
        const Vec3 seen = car.axes.toLocal(walker.place() - car.position);
        isInside = isInside || (std::abs(seen.x) < 0.9f && std::abs(seen.z) < 2.2f);
    }
    check(flew > 0.3f && !isInside && std::abs(walker.place().z) > 1, "a car that drives into him throws him aside");
    check(lowest < 0.4f && walker.isDown(), std::format("... and down, and there no key helps him (his head is {:.2f} m high)", lowest).c_str());
    walk({}, 3);
    check(!walker.isDown() && headOf().y > 1.5f && near(walker.posture().hips, moving({}).hips, 0.03f), "... until he has got up, and stands as before");
    car.velocity = {};
    walk({}, 1);
    const Vec3 before = walker.place();
    car.position = before + Vec3{0, 0.5f, 1.2f};
    walk({}, 0.3f, {&car, 1});
    check(near(walker.place(), before, 0.3f), "one that stands does nothing");
    walk({.ahead = 1, .sprints = true}, 0.4f, {&car, 1});
    check(!walker.isDown(), "... not even when he runs into it");

    walker.begin({0, 0, 0}, {0, 0, 1});
    const auto away = [&] {
        walk({}, 1.5f);
        return length(walker.camera().position - walker.place() - kUp * 1.6f);
    };
    const float close = away();
    walker.setNearness(Nearness::Far);
    const float far_ = away();
    walker.setNearness(Nearness::Eyes);
    const float inHisEyes = away();
    check(inHisEyes < 0.25f && close > 2.2f && close < 3 && far_ > 4.4f, "three cameras: close, far, and in his eyes");
    check(walker.hidden() == blur::kHead, "... where he doesn't see his own head");
    walk({.lookRight = 500}, 0.5f);
    const float turned = std::atan2(walker.camera().axes.forward.x, walker.camera().axes.forward.z);
    check(turned > 0.5f && walker.axes().forward.z > 0.99f, "he can turn his head there");
    walk({.lookRight = 600}, 1);
    check(walker.axes().forward.x > 0.3f, "... and his feet follow when it can't go further");
    const Vec3 looks = walker.camera().axes.forward, from = walker.place();
    walk({.ahead = -1}, 1);
    check(dot(walker.place() - from, looks) < -1.2f && dot(walker.camera().axes.forward, looks) > 0.99f, "he walks backwards and goes on looking ahead");
    walk({.right = 1}, 1);
    check(dot(walker.camera().axes.forward, looks) > 0.99f, "... and steps aside");
    walk({.lookUp = -5000}, 0.5f);
    check(walker.camera().axes.forward.y < -0.95f, "... or looks at his feet");
    walker.begin({0, 0, 4.7f}, {0, 0, 1});
    walk({.ahead = 1, .crouches = true}, 1);
    check(walker.camera().position.z < 5, "his eyes stay on this side of a wall");
    walker.setNearness(Nearness::Close);
    walker.begin({0, 0, 0}, {0, 0, 1}, {0, 0, 9});
    walk({}, 0.5f);
    check(walker.isDown() && walker.place().z > 1.5f, "who jumps out of a car that drives falls");
    walk({}, 4);
    check(!walker.isDown(), "... and gets up");
    walker.begin({0, 0, 0}, {0, 0, 1});
    walk({}, 1);
    check(walker.camera().axes.forward.z > 0.9f, "... behind him");
    walk({.lookRight = 900, .holds = true}, 0.4f);
    check(walker.camera().axes.forward.x > 0.9f, "the mouse looks around");
    walk({.ahead = 1}, 0.5f);
    check(walker.axes().forward.x > 0.9f, "... and he walks where it looks");
    walk({.right = -1}, 3);
    check(std::abs(walker.camera().axes.forward.x) < 0.95f, "with the keys alone, the camera comes along");
}

/// Somebody who walks. With a folder his body can be looked at there, in several postures.
void walking(const char* folder)
{
    constexpr Vec3 kLeftBall{-0.155f, -0.013f, 0.119f}, kRightBall{0.155f, -0.013f, 0.119f}, kLeftHeel{-0.15f, -0.013f, -0.055f};
    const Bones still = bonesOf(moving({}));
    check(near(onBody(still, bone::LeftFoot, kLeftBall).y, 0, 0.004f) && near(onBody(still, bone::RightFoot, kRightBall).y, 0, 0.004f), "who stands has both feet on the ground");
    check(onBody(still, bone::Head, {0, 1.70f, 0}).y > 1.66f && onBody(still, bone::LeftHand, {-0.6f, 1.0f, 0.2f}).y < 0.92f, "... upright, with his arms down");

    for (const auto& [speed, crouch, name] : {std::tuple{1.6f, 0.0f, "walking"}, std::tuple{6.0f, 0.0f, "running"}, std::tuple{1.0f, 1.0f, "crouching"}}) {
        float slid = 0, lowest = 1, highest = 0, jump = 0, both = 0, place = 0;
        std::optional<Vec3> stood, before;
        constexpr int kPictures = 200;
        for (int i = 0; i < kPictures; ++i) {
            const float phase = static_cast<float>(i) / kPictures, step = speed / stepsPerSecond(speed, crouch) / kPictures;
            place = step * static_cast<float>(i);
            const Bones bones = bonesOf(moving({.phase = phase, .speed = speed, .crouch = crouch}));
            const Vec3 ball = onBody(bones, bone::LeftFoot, kLeftBall) + Vec3{0, 0, place}, heel = onBody(bones, bone::LeftFoot, kLeftHeel);
            const Vec3 other = onBody(bones, bone::RightFoot, kRightBall);
            lowest = std::min({lowest, ball.y, heel.y, other.y});
            highest = std::max(highest, ball.y);
            if (ball.y < 0.012f && heel.y < 0.05f) {
                if (stood)
                    slid = std::max(slid, std::abs(ball.z - stood->z));
                else
                    stood = ball;
            }
            both += ball.y < 0.02f && other.y < 0.02f ? 1 : 0;
            const Vec3 hips = onBody(bones, bone::Hips, {0, 0.873f, 0.032f});
            if (before)
                jump = std::max(jump, length(hips - *before));
            before = hips;
        }
        check(slid < (speed > 3 ? 0.09f : 0.03f), std::format("{}, his foot stays where it stands (it slides {:.0f} mm)", name, slid * 1000).c_str());
        check(lowest > -0.02f && highest > 0.03f, std::format("... and isn't in the ground ({:.0f} mm), but goes up on its way ({:.0f} mm)", lowest * 1000, highest * 1000).c_str());
        check((both > 0) == (speed < 3), speed < 3 ? "... with both of them down at times" : "... with none of them down at times");
        check(jump < 0.012f, std::format("... and his hips move softly ({:.1f} mm)", jump * 1000).c_str());
    }

    const auto far = [](const Bones& bones, std::size_t one, std::size_t part, const Vec3& asMade) { return length(onBody(bones, one, asMade) - onBody(bones, part, asMade)); };
    const Bones runs = bonesOf(moving({.phase = 0.3f, .speed = 6, .air = 0.4f, .lookRight = 0.5f}));
    check(far(runs, bone::LeftThigh, bone::LeftShin, {-0.122f, 0.468f, 0.059f}) < 0.002f && far(runs, bone::RightShin, bone::RightFoot, {0.150f, 0.074f, 0.001f}) < 0.004f
              && far(runs, bone::LeftArm, bone::LeftForearm, {-0.385f, 1.2f, 0.043f}) < 0.002f, "nothing comes off him");

    // A driver, roughly: legs ahead, hands up at the wheel.
    Posture sits = moving({});
    sits.hips = {-0.4f, -0.05f, -0.25f};
    for (const std::size_t part : {bone::LeftThigh, bone::RightThigh})
        sits.turns[part] = Axes{}.turnedAround({1, 0, 0}, -80 * kRadians);
    for (const std::size_t part : {bone::LeftShin, bone::RightShin})
        sits.turns[part] = Axes{}.turnedAround({1, 0, 0}, -25 * kRadians);
    const Bones driver = bonesOf(sits), beside = asPassenger(driver, true), behind = asPassenger(driver, false);
    check(onBody(beside, bone::Hips, {0, 0.873f, 0}).x > 0.35f && onBody(behind, bone::Hips, {0, 0.873f, 0}).x < -0.35f, "a passenger sits on the other side");
    bool rests = true;
    for (const Bones* passenger : {&beside, &behind}) {
        const Vec3 hand = onBody(*passenger, bone::LeftHand, {-0.565f, 1.055f, 0.153f});
        const Vec3 hip = onBody(*passenger, bone::LeftThigh, {-0.093f, 0.865f, 0.047f}), knee = onBody(*passenger, bone::LeftThigh, {-0.122f, 0.468f, 0.059f});
        const float away = length(cross(hand - hip, normalized(knee - hip, {})));
        rests = rests && away > 0.06f && away < 0.16f && dot(hand - hip, normalized(knee - hip, {})) > 0.05f;
    }
    check(rests, "... with his hands on his legs");

    const Vec3 left{-0.4f, 0.8f, 0.1f}, right{0.4f, 0.8f, 0.1f};
    check(near(onSeat(Seat::Wheel, left), left) && near(onSeat(Seat::Front, left), right) && near(onSeat(Seat::Front, right), left), "the seat in front is on the other side");
    check(onSeat(Seat::RearRight, left).x > 0 && onSeat(Seat::RearRight, right).x > 0 && onSeat(Seat::RearLeft, left).x < 0 && onSeat(Seat::RearLeft, right).x < 0
              && onSeat(Seat::RearLeft, left).z < left.z - 0.5f, "... and the rear ones are where they say, wherever the wheel is");

    if (folder == nullptr)
        return;
    std::ofstream file(std::filesystem::path(folder) / "postures.raw", std::ios::binary);
    const auto write = [&file](const Bones& bones) { file.write(reinterpret_cast<const char*>(bones.data()), sizeof(bones)); };
    write(still);
    for (const auto& [speed, crouch] : {std::pair{1.6f, 0.0f}, std::pair{6.0f, 0.0f}, std::pair{1.0f, 1.0f}})
        for (int i = 0; i < 8; ++i)
            write(bonesOf(moving({.phase = static_cast<float>(i) / 8, .speed = speed, .crouch = crouch})));
    write(bonesOf(moving({.phase = 0.1f, .speed = 3, .air = 1})));
    write(bonesOf(moving({.crouch = 1})));
    for (int i = 1; i <= 8; ++i)
        write(bonesOf(moving({.down = static_cast<float>(i) / 8})));
    for (int i = 1; i <= 8; ++i)
        write(bonesOf(moving({.down = static_cast<float>(i) / 8, .onFace = true})));
    write(driver);
    write(beside);
    write(behind);
}

/// The panel. With a folder it can be looked at there, too.
void panel(const char* folder)
{
    using Mouse = Hint::Mouse;
    const Hint hint{"Free camera",
                    {{{{"W"}, {"A"}, {"S"}, {"D"}}, "fly"},
                     {{{"E"}, {"Q"}}, "up, down"},
                     {{{"Shift"}}, "faster"},
                     {{{"Alt"}, {"", Mouse::Wheel}}, "fly speed: 0.9 m/s"},
                     {{{"", Mouse::Right}}, "look around"},
                     {{{"", Mouse::Right}, {"", Mouse::Wheel}}, "zoom"},
                     {{{"H"}}, "HUD off, on"},
                     {{{"C"}}, "back to the car"},
                     {{}, "Stand in the way of a car: it stops"}}};
    const auto began = std::chrono::steady_clock::now();
    const Drawing drawing = draw(hint, 1), larger = draw(hint, 2);
    const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began).count();
    check(drawing.width > 300 && drawing.width < 600 && drawing.height > 200 && drawing.height < 440, "the panel is as large as it should be");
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

/// What the plugins of two players say to each other, and that nothing else is taken for it.
void talking()
{
    std::vector<std::vector<std::byte>> said;
    std::vector<std::optional<std::uint8_t>> whom;
    const Talk::Send send = [&](std::span<const std::byte> message, std::optional<std::uint8_t> to) {
        said.emplace_back(message.begin(), message.end());
        whom.push_back(to);
    };
    const auto forSeconds = [&](Talk& talk, float seconds) {
        said.clear();
        whom.clear();
        for (int i = 0; i < static_cast<int>(seconds * 60); ++i)
            talk.step(1.0f / 60, send);
        return said.size();
    };

    Talk talk;
    check(forSeconds(talk, 2) == 0, "who isn't in a race says nothing");
    Report report;
    report.car = 3;
    talk.set(report);
    const std::size_t first = forSeconds(talk, 1);
    check(first >= 5 && first <= 8 && forSeconds(talk, 10) <= 11, "at the wheel of his own car: some words at first, and then one a second");
    report.place = Place::Seat;
    report.seat = Seat::RearLeft;
    report.car = 7;
    report.lends = true;
    talk.set(report);
    talk.step(1.0f / 60, send);
    std::optional<Talk::Word> word = Talk::understand(said.back());
    const Report* heard = word ? std::get_if<Report>(&word->what) : nullptr;
    check(said.size() > 0 && heard != nullptr && heard->place == Place::Seat && heard->seat == Seat::RearLeft && heard->car == 7 && heard->lends,
          "a change is said at once, and understood");

    report = {.place = Place::Foot, .car = 7, .lends = true, .at = {1234.5f, -3, 8}, .velocity = {1, 0, -6}, .yaw = -3, .steps = 1.4f,
              .movement = {.time = 50, .phase = 0.3f, .speed = 6.1f, .crouch = 0.5f, .turning = -2, .lookRight = 0.7f, .down = 1, .onFace = true}};
    talk.set(report);
    const std::size_t onFoot = forSeconds(talk, 2);
    word = Talk::understand(said.back());
    heard = word ? std::get_if<Report>(&word->what) : nullptr;
    check(onFoot >= 27 && onFoot <= 32 && said.back().size() < 100, "on foot he says 15 times a second where he is, in less than 100 bytes");
    check(heard != nullptr && near(heard->at, report.at) && near(heard->velocity, report.velocity) && near(heard->yaw, -3) && near(heard->steps, 1.4f) && heard->lends
              && near(heard->movement.speed, 6.1f) && near(heard->movement.turning, -2) && near(heard->movement.down, 1) && heard->movement.onFace,
          "... and how he moves");

    talk.set(Report{.place = Place::Wheel, .car = 7}, Steering{7, true, 1, 0, -0.25f, 0.5f}, std::uint8_t{7});
    const std::size_t steers = forSeconds(talk, 1);
    word = Talk::understand(said.back());
    const Steering* steering = word ? std::get_if<Steering>(&word->what) : nullptr;
    check(steers > 30 && steering != nullptr && whom.back() == std::uint8_t{7} && steering->car == 7 && steering->handbrake && near(steering->throttle, 1)
              && near(steering->steering, -0.25f) && near(steering->lean, 0.5f), "his steering goes 30 times a second to the player whose car it is");

    // Nobody knows what comes out of a network.
    talk.set(report);
    talk.step(1, send);
    const std::vector<std::byte> good = said.back();
    int refused = 0;
    for (std::size_t size = 0; size < good.size(); ++size)
        refused += Talk::understand(std::span(good).first(size)) ? 0 : 1;
    check(refused == static_cast<int>(good.size()), "half a message is none");
    std::mt19937 random(7);
    bool isSane = true;
    for (int i = 0; i < 200000; ++i) {
        std::vector<std::byte> bytes = good;
        for (int j = 0; j < 1 + i % 5; ++j)
            bytes[random() % bytes.size()] = static_cast<std::byte>(random());
        if (const auto got = Talk::understand(bytes))
            if (const auto* one = std::get_if<Report>(&got->what); one != nullptr && one->place == Place::Foot)
                isSane = isSane && length(one->at) < 2e5f && length(one->velocity) < 400 && std::abs(one->yaw) <= 4 && one->movement.down >= 0 && one->movement.down <= 1
                      && one->movement.speed >= 0 && one->movement.speed < 201 && std::isfinite(one->movement.phase);
    }
    check(isSane, "whatever comes, nothing impossible gets through");
}

/// Four players: 1 has a car and two computers' cars, 2 is the one who sits here, 3 and 5 are others. 4 doesn't have the plugin.
void company()
{
    const std::vector<Others::Known> players{{1, 1, "Kim"}, {3, 2, "Lee"}, {4, 3, "Max"}, {5, 4, "Noa"}};
    constexpr std::uint8_t kBot = 9;
    Others others;
    std::uint16_t count = 0;
    std::map<std::uint8_t, Report> now{{1, {.car = 1, .lends = true}}, {3, {.car = 3, .lends = true}}, {5, {.car = 5}}};
    Others::Self self{.number = 2, .drives = std::uint8_t{2}};
    const auto pass = [&](float seconds) {
        ++count;
        for (const auto& [number, report] : now)
            others.hear(number, count, report);
        for (float left = seconds; left > 0; left -= 1.0f / 60)
            others.update(1.0f / 60, self, players);
    };
    pass(0.1f);
    check(others.player(1)->name == "Kim" && others.player(2) == nullptr && others.player(kBot) == nullptr, "everybody knows whose a car is");
    check(others.mayDrive(2) && !others.mayDrive(1) && !others.mayDrive(4), "nobody can drive a car whose player is in it, or of whom one hears nothing");
    check(others.mayDrive(kBot, std::uint8_t{2}) && others.mayDrive(kBot, std::uint8_t{1}), "... but a computer's, here and on another PC");
    check(!others.mayDrive(kBot, std::uint8_t{4}), "... unless nobody there would understand it");

    now[1].place = Place::Foot;
    now[5].place = Place::Foot;
    pass(0.1f);
    check(others.mayDrive(1) && !others.mayDrive(5), "his player has got out: now one can, when he lends it");
    now[1].place = Place::Seat; // of his own car
    now[1].seat = Seat::Front;
    pass(0.1f);
    check(others.mayDrive(1), "... or when he only rides along in it");

    self.drives = std::uint8_t{1};
    pass(0.1f);
    check(others.mayDrive(1), "who has taken the wheel keeps it");
    now[3] = {.place = Place::Wheel, .car = 1, .lends = true};
    pass(0.1f);
    check(others.mayDrive(1) && others.seatOf(*others.player(3)) == Seat::Front, "two at the same moment: it is the one with the lower number");
    self.number = 6;
    pass(0.1f);
    check(!others.mayDrive(1) && others.seatOf(*others.player(3)) == Seat::Wheel, "... on both PCs");
    self = {.number = 2, .drives = std::nullopt};
    pass(0.1f);
    check(!others.mayDrive(1) && others.guestAt(1)->number == 3, "nobody can throw out another guest");
    now[1] = {.car = 1, .lends = true};
    pass(0.1f);
    check(others.seatOf(*others.player(3)) == Seat::Front && !others.mayDrive(1), "his player is back: the guest moves over");
    now[3] = {.place = Place::Wheel, .car = 2, .lends = true};
    self.drives = std::uint8_t{2};
    pass(0.1f);
    check(others.seatOf(*others.player(3)) == Seat::Front, "... in the car of the player here as well");
    self.drives.reset();
    pass(0.1f);
    check(others.seatOf(*others.player(3)) == Seat::Wheel && others.wheelOf(2).isTaken && !others.wheelOf(2).steering, "who drives it but says nothing about how lets it roll");
    others.hear(3, 100, Steering{.car = 2, .throttle = 0.5f});
    pass(0.1f);
    check(others.wheelOf(2).steering && near(others.wheelOf(2).steering->throttle, 0.5f) && !others.wheelOf(1).isTaken, "... and otherwise it does what he wants");
    others.hear(3, 99, Steering{.car = 2, .throttle = 1});
    check(near(others.wheelOf(2).steering->throttle, 0.5f), "what comes too late doesn't count");
    pass(0.6f);
    check(!others.wheelOf(2).steering, "after half a second without a word nobody steers");
    for (int i = 0; i < 300; ++i)
        others.update(1.0f / 60, self, players);
    check(!others.player(3)->isHeard && !others.guestAt(2), "whoever says nothing for long is where the game has him");
    others.hear(3, 1, now[3]);
    others.update(1.0f / 60, self, players);
    check(others.player(3)->isHeard, "... and who has started anew is heard again");
    others.forget();
    check(others.all().empty(), "after the race everything is forgotten");
}

/// Somebody walks on another PC. His words come 15 times a second, not evenly, and a fifth of them never.
void farAway()
{
    const std::vector<Others::Known> players{{3, 1, "Lee"}};
    const Others::Self self{.number = 2, .drives = std::uint8_t{2}};
    std::mt19937 random(3);
    std::uniform_real_distribution<float> any(0, 1);
    Walker walker([](const Vec3& from, const Vec3& to) { return Contact{from.y > 0 && to.y < 0 ? from.y / (from.y - to.y) : 1.0f, kUp}; },
                  [](const Vec3&, const Vec3&) { return 1.0f; });
    walker.begin({10, 0, 10}, {0, 0, 1});
    struct Late {
        float at;
        std::uint16_t count;
        Report report;
    };
    std::vector<Late> onTheWay;
    Others others;
    const Settings settings;
    float time = 0, sinceWord = 1, farthest = 0, jerk = 0, step = 0;
    std::uint16_t count = 0;
    std::optional<Vec3> before, moved;
    std::optional<float> phase;
    for (int picture = 0; picture < 60 * 20; ++picture) {
        constexpr float kPicture = 1.0f / 60;
        time += kPicture;
        const int part = picture / 120 % 5; // runs, stands, walks aside, crouches, runs back
        walker.update(kPicture, {.right = part == 2 ? 1.0f : 0.0f, .ahead = part == 0 || part == 3 ? 1.0f : part == 4 ? -1.0f : 0.0f, .sprints = part == 0 || part == 4, .crouches = part == 3},
                      settings.foot, settings.mouse, {});
        if ((sinceWord += kPicture) >= 1.0f / 15) {
            sinceWord = 0;
            if (any(random) > 0.2f)
                onTheWay.push_back({time + 0.02f + 0.05f * any(random), ++count,
                                    {.place = Place::Foot, .car = 3, .at = walker.place(), .velocity = walker.velocity(), .yaw = walker.yaw(), .steps = walker.steps(), .movement = walker.movement()}});
        }
        std::erase_if(onTheWay, [&](const Late& late) {
            if (late.at > time)
                return false;
            others.hear(3, late.count, late.report);
            return true;
        });
        others.update(kPicture, self, players);
        const Others::One& one = others.all().front();
        if (!one.isOnFoot() || picture < 60)
            continue;
        farthest = std::max(farthest, length(one.at - walker.place()));
        if (before) {
            const Vec3 now = one.at - *before;
            if (moved)
                jerk = std::max(jerk, length(now - *moved));
            moved = now;
        }
        before = one.at;
        if (phase)
            step = std::max(step, std::abs(std::remainder(one.movement.phase - *phase, 1.0f)));
        phase = one.movement.phase;
    }
    check(farthest < 1.3f, std::format("who walks far away is seen where he is (at most {:.2f} m beside it)", farthest).c_str());
    check(jerk < 0.06f, std::format("... without jerks (at most {:.0f} mm from one picture to the next)", jerk * 1000).c_str());
    check(step < 0.12f, std::format("... and his legs don't jump ({:.2f} of two steps)", step).c_str());

    const Drawing name = drawName("Twin 2", 1), larger = drawName("Twin 2", 2);
    int bright = 0, dark = 0;
    for (const std::uint32_t pixel : name.pixels) {
        bright += (pixel >> 8 & 255) > 220;
        dark += pixel >> 24 > 100 && (pixel >> 8 & 255) < 40;
    }
    check(name.width > 50 && name.width < 110 && name.height > 20 && name.height < 50 && larger.width > 1.7f * name.width && bright > 100 && dark > 200,
          "his name is white with a dark edge");
}

/// The round map: where it shows a place, and what is drawn there. The numbers are from the game, at 1920 x 1080.
void map(const char* folder)
{
    blur::DisplayCamera camera{};
    camera.toPicture[0][0] = 1;
    camera.toPicture[1][1] = 1.777f;
    camera.toPicture[2][3] = 1;
    camera.toPicture[3][3] = 42.65f;
    blur::Map map{};
    map.right = {-0.727f, 0.691f, 0};
    map.up = {-0.691f, -0.727f, 0};
    map.back = {0, 0, 1};
    map.place = {29.365f, 16.441f, 0};
    map.width = map.height = 10;
    map.edge = 0.75f;
    map.middle = {-113.346f, 1.83f, 1211.935f};
    map.metres = 750;
    const auto pixel = [&](const Vec3& world) {
        const blur::OnPicture there = placeOn(map, camera, world);
        return Vec3{(there.x + 1) * 960, (1 - there.y) * 540, 0};
    };
    const Vec3 middle = pixel(map.middle), car = pixel({-158.85f, 0.763f, 972.794f}), far_ = pixel({4000, 0, 900});
    check(near(middle, {1620.9f, 170.1f, 0}, 0.5f) && near(car, {1680, 128, 0}, 2), "the map shows a place where the game does");
    const Vec3 farther = pixel({8000, 0, 900 - (1211.935f - 900) * 0.968f});
    check(near(length(far_ - middle), 84.4f, 0.3f) && near(far_, farther, 1.5f), "... and at its edge what is too far away");

    const Drawing mark = drawCarMark(1), larger = drawCarMark(2);
    const auto at = [](const Drawing& drawing, int x, int y) { return drawing.pixels[y * drawing.width + x]; };
    check(mark.width == 28 && larger.width == 56 && at(mark, 0, 0) >> 24 == 0 && at(mark, 14, 14) >> 24 == 255, "the mark is a small tile with round corners");
    bool even = true;
    for (int y = 0; y < larger.height; ++y)
        for (int x = 0; x < larger.width / 2; ++x)
            even = even && at(larger, x, y) == at(larger, larger.width - 1 - x, y);
    check(even && (at(larger, 28, 36) >> 8 & 255) > 230 && (at(larger, 28, 20) >> 8 & 255) < 60, "... with a car on it, and both its sides are the same");
    if (folder == nullptr)
        return;
    for (const auto& [name, one] : {std::pair{"mark", &mark}, {"mark large", &larger}}) {
        std::ofstream file(std::filesystem::path(folder) / std::format("{}.raw", name), std::ios::binary);
        file << one->width << " " << one->height << "\n";
        file.write(reinterpret_cast<const char*>(one->pixels.data()), static_cast<std::streamsize>(one->pixels.size() * 4));
    }
}

void files()
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "BlurAdvancedCameraTest";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    const std::filesystem::path plugin = folder / "BlurAdvancedCamera.asi", json = folder / kSettingsFile;
    const auto textOf = [](const std::filesystem::path& file) { return settings::contentOf(file).value_or(""); };
    const std::string first = textOf(FIRST_SETTINGS);
    SettingsFile file(plugin);
    Settings settings = file.load().value_or(Settings{.key = 0});
    check(settings.key == 'C' && settings.order.size() == 4 && near(settings.far_.distance, 1.6f), "without the file everything has its default");

    file.create(first);
    settings = file.load().value_or(Settings{.key = 0});
    const Settings usual;
    check(textOf(json) == first && settings.key == usual.key && settings.order == usual.order && settings.last == usual.last && settings.remember && !settings.gameButton,
          "when there is none, the plugin writes one, and it says what is the default");
    check(settings.free.keys == usual.free.keys && settings.free.fast == usual.free.fast && settings.free.hud == usual.free.hud && near(settings.free.speed, usual.free.speed) && settings.free.hint
              && settings.foot.key == usual.foot.key && settings.foot.keys == usual.foot.keys && settings.foot.home == usual.foot.home && settings.foot.chauffeur == usual.foot.chauffeur
              && settings.foot.sprints == usual.foot.sprints && settings.foot.crouches == usual.foot.crouches && settings.foot.jumps == usual.foot.jumps && near(settings.foot.walk, usual.foot.walk)
              && near(settings.foot.sprint, usual.foot.sprint) && !settings.foot.mouseAlone && settings.foot.carsStop && settings.foot.carOnMap && settings.foot.hint,
          "... about all keys");
    check(settings.mouse.button == usual.mouse.button && settings.mouse.looksAround && !settings.mouse.invertY && near(settings.mouse.returnAfter, usual.mouse.returnAfter)
              && near(settings.close.distance, usual.close.distance) && near(settings.far_.height, usual.far_.height) && near(settings.interior.fieldOfView, usual.interior.fieldOfView)
              && settings.interior.showsArms && settings.interior.showsBody && settings.interior.showsHead && !settings.interior.hasShadow && settings.players.together && settings.players.lendCar
              && settings.players.names,
          "... and about the views");

    std::ofstream(json) << R"({
        "views": { "key": "F9", "order": ["far", "Interior", "far"], "last": "interior" },
        "mouse": { "button": "MOUSE4", "sensitivity": 2.5, "return_after": "abc" },
        "interior": { "head": false, "body": false },
        "free": { "keys": ["UP", "DOWN", "LEFT", "RIGHT", "PAGEUP", "PAGEDOWN"], "fast": "ctrl", "speed": 12.5, "hud": "F6", "hint": false },
        "on_foot": { "key": "G", "keys": ["UP", "DOWN", "LEFT"], "crouch": "C", "walk_speed": 1.5, "mouse_alone": true, "home": "H", "car_on_map": false },
        "cars": { "42": { "name": "other", "interior": { "eyes": [0.1, -0.05, 0.2] }, "far": { "distance": 1.3 } } }
    })";
    settings = file.load().value_or(Settings{});
    check(settings.key == 0x78 && settings.order == std::vector{View::Far, View::Interior} && settings.last == View::Interior, "the key and the order are read");
    check(near(settings.mouse.sensitivity, 2.5f) && near(settings.mouse.returnAfter, 2) && settings.mouse.button == 5, "numbers are read, and nonsense keeps the default");
    check(!settings.interior.showsHead && settings.interior.showsArms && !settings.interior.showsBody, "what is shown of the driver is read");
    check(settings.free.keys == std::array{0x26, 0x28, 0x25, 0x27, 0x21, 0x22} && settings.free.fast == 0x11 && settings.free.hud == 0x75 && near(settings.free.speed, 12.5f) && !settings.free.hint,
          "the free camera can have other keys");
    check(settings.foot.key == 'G' && settings.foot.keys == usual.foot.keys && settings.foot.crouches == 'C' && near(settings.foot.walk, 1.5f) && settings.foot.mouseAlone && settings.foot.home == 'H'
              && !settings.foot.carOnMap, "... and so can walking, unless one is missing");
    file.hasChanged();
    check(!file.hasChanged(), "nobody has touched the file since");
    std::filesystem::last_write_time(json, std::filesystem::last_write_time(json) + std::chrono::seconds(2));
    check(file.hasChanged() && !file.hasChanged(), "a change of the file is noticed, once");
    Places car = file.loadCar(42);
    check(car.interior && near(*car.interior, {0.1f, -0.05f, 0.2f}) && car.far_ && near(car.far_->distance, 1.3f) && near(car.far_->height, 0.15f) && !car.close, "the places in a car are read");

    file.saveCar(1824408423, "chiron", View::Interior, {.interior = Vec3{0.01f, 0.02f, -0.03f}});
    file.saveCar(1824408423, "chiron", View::Close, {.close = Settings::Behind{0.5f, 0.25f}});
    car = file.loadCar(1824408423);
    check(car.interior && near(*car.interior, {0.01f, 0.02f, -0.03f}) && car.close && near(car.close->distance, 0.5f) && near(car.close->height, 0.25f), "moved cameras are saved");
    check(textOf(json).find("\"name\": \"chiron\"") != std::string::npos && file.loadCar(42).interior, "... with the name of the car, and the others stay");
    file.saveCar(1824408423, "chiron", View::Interior, {});
    check(!file.loadCar(1824408423).interior && file.loadCar(1824408423).close, "one goes back to where it was");
    file.saveCar(1824408423, "chiron", View::Close, {});
    check(textOf(json).find("1824408423") == std::string::npos && file.loadCar(42).interior, "... and with the last one, nothing of the car is left in the file");
    file.saveLast(View::Far);
    file.saveSpeed(20.04f);
    settings = file.load().value_or(Settings{});
    check(settings.last == View::Far && near(settings.free.speed, 20) && settings.free.hud == 0x75, "the last view and how fast it was are saved");
    std::ofstream(json) << "{ \"views\": { ";
    check(!file.load(), "while somebody makes a mistake in it, all stays as it is");

    std::filesystem::remove_all(folder);

    // What an add-on car says.
    int complaints = 0;
    const settings::Complain complain = [&complaints](const std::string&) { ++complaints; };
    const Places places = placesIn(R"({ "interior": { "eyes": [0.022, -0.03, -0.034] }, "far": { "distance": 1.7, "height": 0.2 } })", complain);
    check(places.interior && near(*places.interior, {0.022f, -0.03f, -0.034f}) && places.far_ && near(places.far_->distance, 1.7f) && near(places.far_->height, 0.2f) && !places.close && complaints == 0, "a car says where its cameras are");
    check(near(placesIn(R"({ "interior": { "eyes": [0, 1.18, 0] } })", complain).interior.value_or(Vec3{}), {0, 1, 0}) && complaints == 0, "... within reach");
    check(placesIn(std::nullopt, complain).isEmpty() && complaints == 0 && placesIn("{ \"eyes\": 3 }", complain).isEmpty() && complaints == 1, "... or nothing");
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
    onFoot();
    walking(count > 1 ? words[1] : nullptr);
    panel(count > 1 ? words[1] : nullptr);
    map(count > 1 ? words[1] : nullptr);
    talking();
    company();
    farAway();
    files();
    std::printf(g_failed == 0 ? "\nEverything works.\n" : "\n%d things are wrong.\n", g_failed);
    return g_failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
