// Tries the views without the game: a car on an empty plane, the game's camera 5 m behind it, and a player with a mouse.

#include "Keys.hpp"
#include "Settings.hpp"
#include "Views.hpp"
#include "game/Cameras.hpp"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <random>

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
    now.car.speed = 30;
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
    now.car.speed = 0;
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
    std::filesystem::remove(ini);
    settings = file.load();
    check(settings.key == 'C' && settings.order.size() == 4 && near(settings.far_.distance, 1.6f), "without the file everything has its default");
    file.create("[Views]\nKey=X\n");
    check(file.load().key == 'X', "when there are none, the plugin writes some");
    std::filesystem::remove(ini);
}

} // namespace

int main()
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
    files();
    std::printf(g_failed == 0 ? "\nEverything works.\n" : "\n%d things are wrong.\n", g_failed);
    return g_failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
