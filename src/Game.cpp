#include "Game.hpp"

#include "Log.hpp"

#include <algorithm>
#include <format>
#include <utility>

namespace camera {
namespace {

using namespace std::chrono_literals;

/// The driver's figure sits 0.4 m beside the point the car gives for him. Its head turns 0.73 m above that and 0.22 m behind
/// it (the pose neutral_base of the game); the eyes are higher and further ahead.
constexpr float kHeadSide = 0.398f;
constexpr float kEyesUp = 0.83f, kEyesForward = -0.05f;
constexpr float kAtHead = 0.35f; ///< metres from there: his head would be in the picture

constexpr float kNearInside = 0.04f; ///< in the car, things may be this near
constexpr auto kReading = 500ms;     ///< so often it looks whether the settings have changed
constexpr auto kPause = 1s;          ///< no picture for so long: there was a menu, and the key and the mouse were meant for that

constexpr float kLongest = 0.1f;     ///< seconds between two pictures of the free camera, at most: after a hitch it doesn't jump
constexpr float kFaster = 1.25f;     ///< times as fast for one notch of the wheel
constexpr float kZoom = 0.93f;       ///< of the photo mode, for one notch: so much of the view is left
constexpr float kPhotoSeconds = 1.0f / 30; ///< the photo mode moves its camera as if every picture took so long
constexpr float kPhotoInCar = 0.08f; ///< it is made for the street: so much of its speed is left between the seats
constexpr float kHintSeconds = 12, kSpeedSeconds = 2.5f;

Pose poseOf(const blur::Camera& camera) { return {camera.position, axesOf(camera.turn), camera.fieldOfView}; }

Vec3 eyesOf(const blur::CarRecord& car)
{
    const float wheel = car.steeringWheel.x; // a few cars don't say where it is
    const float side = std::abs(wheel) > 0.1f ? wheel : car.rightHandDrive ? kHeadSide : -kHeadSide;
    return car.driver + Vec3{side, kEyesUp, kEyesForward};
}

/// 0 to 1: how much there is to see of something that stays for so many seconds.
float shownOf(std::chrono::duration<float> since, float seconds)
{
    return std::clamp(std::min(since.count() / 0.2f, (seconds - since.count()) / 0.6f), 0.0f, 1.0f);
}

} // namespace

Game::Game(const SettingsFile& file)
    : m_file(file), m_views(file.load(), [this](const Vec3& from, const Vec3& to) { return blur::freeWay(*m_vehicle, from, to); })
{
    useSettings();
}

void Game::useSettings()
{
    const Settings& settings = m_views.settings();
    m_input.setKeys(settings);
    m_speed = settings.free.speed;
}

/// Somebody has changed the file while the game runs.
void Game::readSettings()
{
    m_views.setSettings(m_file.load());
    useSettings();
    if (m_vehicle != nullptr)
        meetCar();
}

/// The player has another car, or a race begins. The file is read again for it: BlurAddOns may have written there meanwhile.
void Game::meetCar()
{
    m_number = m_vehicle->number;
    const blur::CarRecord* record = blur::recordOf(m_number);
    m_eyes = record != nullptr ? std::optional(eyesOf(*record)) : std::nullopt;
    m_seat = m_eyes.value_or(Vec3{});
    m_name = record != nullptr && record->picture != nullptr ? record->picture : "";
    const SettingsFile::Car car = m_file.loadCar(m_number);
    m_views.setCar(car.own, car.addOn);
}

/// The first player's cameras, and his car. False: there are none, as in the menus.
bool Game::meetFeed(const blur::Cameras& cameras)
{
    blur::Feed* feed = cameras.playerCount > 0 && cameras.players != nullptr ? cameras.players[0].feed : nullptr;
    const bool complete = feed != nullptr && feed->shown != nullptr && feed->behind != nullptr;
    const blur::Vehicle* vehicle = complete ? blur::vehicleOf(*feed) : nullptr;
    if (vehicle == nullptr) {
        m_feed = nullptr;
        m_vehicle = nullptr;
        m_inside = m_tailHidden = m_isFree = m_lastIsOurs = false;
        m_driver = nullptr;
        return false;
    }
    if (feed != m_feed || vehicle != m_vehicle || vehicle->number != m_number) { // another race, or another car
        m_isFree = false;
        m_feed = feed;
        m_vehicle = vehicle;
        meetCar();
        m_gameView = feed->view;
        m_views.startOver();
        if (m_views.view() != View::Normal && feed->view != 0)
            blur::setView(*feed, 0, 0);
    }
    m_driver = blur::driverOf(*vehicle);
    return true;
}

/// The view has changed from `before`. The game doesn't draw the player's car while it shows its camera on the bonnet, so
/// behind our own views it has to show the other one.
void Game::showOther(View before)
{
    if (m_views.view() == before)
        return;
    if (before == View::Normal) {
        m_gameView = m_feed->view;
        if (m_gameView != 0)
            blur::setView(*m_feed, 0, 0);
    }
    else if (m_views.view() == View::Normal && m_gameView != 0)
        blur::setView(*m_feed, m_gameView, 0);
    if (m_views.settings().remember) {
        m_file.saveLast(m_views.view());
        m_file.hasChanged(); // by the plugin itself, so there is nothing new in it
    }
}

/// How often the key for the views was pressed, also long, as long as nothing was moved with it.
int Game::pressesOf(const Input::News& news) { return news.key.presses + (news.key.letGo && !m_moved ? 1 : 0); }

/// The mouse looks around, and a click with its wheel looks ahead again. While the key is held, the same moves the camera
/// itself and puts it back. A press of the key shows the next view.
void Game::readInput(const Input::News& news, bool playerDrives)
{
    const bool wasMoving = m_moving;
    m_moving = playerDrives && news.key.held && m_views.view() != View::Normal;
    m_moved = m_moved && wasMoving;
    if (m_moving && (news.middleClick || news.right != 0 || news.ahead != 0 || news.wheel != 0)) {
        if (news.middleClick)
            m_views.moveBack();
        else
            m_views.move(news.right, news.ahead, news.wheel);
        m_moved = true;
    }
    if (!m_moving && m_moved) {
        m_file.saveCar(m_number, m_name, m_views.view(), m_views.own());
        m_file.hasChanged(); // see showOther
    }
    if (!playerDrives || m_moving)
        return;

    if (news.middleClick)
        m_views.lookAhead();
    else if (!wasMoving)
        m_views.look(news.right, news.ahead, news.holds);
    for (int i = pressesOf(news); i > 0; --i) {
        const View before = m_views.view();
        m_views.next();
        showOther(before);
    }
}

bool Game::onCameraButton(blur::Feed& feed)
{
    if (&feed != m_feed || !feed.mayChange || !feed.isShown)
        return false;
    const View before = m_views.view();
    if (!m_isFree && before == View::Normal && !m_views.settings().gameButton)
        return false; // it changes between its own two
    if (blur::cameraButtonPressed(feed)) {
        if (m_isFree)
            endFree();
        else if (m_views.settings().gameButton)
            m_views.next();
        else
            m_views.show(View::Normal);
        showOther(before);
    }
    return true;
}

bool Game::onWindowMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    m_window = window;
    m_input.hear(message, wParam, lParam);
    // After Alt, Windows would wait for a letter that opens a menu, and the game would stand still. It has no such menu.
    return message == WM_SYSCOMMAND && (wParam & 0xFFF0) == SC_KEYMENU && lParam != VK_SPACE;
}

float Game::sideOfPowerUps() const
{
    // Measured in the game, in its own unit: from the middle of the screen to its upper edge, and to the left end of the icons.
    constexpr float kHalfHeight = 22.5f, kHalfIcons = 8.5f;
    constexpr float kMargin = 0.85f; // the other displays begin at this share of the way to the edge
    RECT size{};
    const bool known = GetClientRect(m_window, &size) && size.bottom > 0;
    const float shape = known ? static_cast<float>(size.right) / static_cast<float>(size.bottom) : 16.0f / 9;
    return kHalfIcons - kMargin * kHalfHeight * shape;
}

Moment Game::momentOf(const blur::Feed& feed, float seconds, bool playerDrives) const
{
    Moment now;
    now.seconds = seconds;
    now.shown = poseOf(*feed.shown);
    now.behind = poseOf(*feed.behind);
    now.onBonnet = feed.view != 0;
    now.stickRight = feed.stickRight;
    now.stickAhead = feed.stickAhead;
    now.playerDrives = playerDrives;
    now.car.position = m_vehicle->position;
    now.car.axes = {m_vehicle->right, m_vehicle->up, m_vehicle->forward};
    now.car.eyes = m_eyes;
    if (m_vehicle->motion != nullptr)
        now.car.velocity = *reinterpret_cast<const Vec3*>(m_vehicle->motion + blur::kSpeedInMotion);
    return now;
}

void Game::onCameras(blur::Cameras& cameras, float seconds)
{
    if (!meetFeed(cameras))
        return;
    const Clock::time_point time = Clock::now();
    const Clock::duration passed = time - m_last;
    if (passed > kPause)
        m_input.take();
    m_last = time;
    if (!m_moving && time - m_read > kReading) {
        m_read = time;
        if (m_file.hasChanged())
            readSettings();
    }

    const bool playerDrives = m_feed->mayChange && m_feed->isShown;
    const Moment now = momentOf(*m_feed, seconds, playerDrives);
    m_car = now.car;
    const Input::News news = m_input.take();
    const bool begins = !m_isFree && playerDrives && news.free % 2 != 0;
    if (m_isFree)
        readFreeInput(news);
    else
        readInput(news, playerDrives);

    Result result;
    if (!m_isFree) {
        result = m_views.update(now);
        result.cut = std::exchange(m_cuts, false) || result.cut;
        if (begins)
            beginFree(result.pose);
    }
    if (m_isFree) // in slow motion it flies as fast as ever, so the game's own seconds don't count
        result = fly(news, std::min(std::chrono::duration<float>(passed).count(), kLongest));
    if (!m_isFree || m_feed->isShown)
        put(result);
    if (m_views.settings().trace)
        trace(*m_feed, result);
}

/// What the player sees next.
void Game::put(const Result& result)
{
    blur::Camera& shown = *m_feed->shown;
    if (result.changed) {
        shown.position = result.pose.position;
        shown.turn = shown.withoutShaking = quaternionOf(result.pose.axes);
        shown.fieldOfView = result.pose.fieldOfView;
    }
    if (result.changed || result.cut) {
        const Pose& last = result.cut ? result.pose : m_lastPose;
        shown.lastPosition = last.position;
        shown.lastTurn = quaternionOf(last.axes);
        shown.lastFieldOfView = last.fieldOfView;
    }
    if (result.inside || m_inside)
        shown.nearBorder = result.inside ? kNearInside : 0.0f;
    if (result.inside && !m_isFree)
        m_seat = m_car.axes.toLocal(result.pose.position - m_car.position);
    m_lastPose = result.pose;
    m_lastIsOurs = result.changed;
    m_inside = result.inside;
    m_tailHidden = result.tailHidden;
    hideDriver(result.inside && (!m_isFree || isAtHead(result.pose.position)));
}

void Game::onEveryPicture(blur::Cameras& cameras)
{
    const blur::Shown shown = blur::whatIsShown();
    if (m_isFree && shown == blur::Shown::Something) { // the race is over
        m_isFree = false;
        saveSpeed();
    }
    m_flies = m_isFree && shown == blur::Shown::Race;
    m_input.setFlying(m_flies);
    if (const bool hides = m_flies && m_wantsNoDisplays; hides != m_hidesDisplays) {
        m_hidesDisplays = hides;
        blur::showDisplays(!hides);
    }
    showHint();
    if (cameras.photo == nullptr)
        m_photo = nullptr;
    else if (cameras.photo == m_photo)
        lookInPhotoMode(*m_photo);
}

// ---- the free camera ----

/// It begins at the picture that would have come next.
void Game::beginFree(const Pose& pose)
{
    m_painter.begin();
    m_isFree = true;
    m_wantsNoDisplays = false;
    m_begun = m_last;
    m_free.begin(pose, m_car);
    if (m_views.view() == View::Normal) { // see showOther
        m_gameView = m_feed->view;
        if (m_gameView != 0)
            blur::setView(*m_feed, 0, 0);
    }
}

void Game::endFree()
{
    m_isFree = false;
    m_cuts = true;
    if (m_views.view() == View::Normal && m_gameView != 0)
        blur::setView(*m_feed, m_gameView, 0);
    saveSpeed();
}

void Game::saveSpeed()
{
    if (std::abs(m_speed - m_views.settings().free.speed) < 0.05f)
        return;
    m_file.saveSpeed(m_speed);
    Settings settings = m_views.settings();
    settings.free.speed = m_speed;
    m_views.setSettings(settings);
    m_file.hasChanged(); // see showOther
}

void Game::readFreeInput(const Input::News& news)
{
    m_moving = m_moved = false;
    if (news.speed != 0) {
        m_speed = std::clamp(m_speed * std::pow(kFaster, news.speed), kSlowest, kFastest);
        m_speedChanged = m_last;
    }
    if (news.display % 2 != 0)
        m_wantsNoDisplays = !m_wantsNoDisplays;
    if (news.free > 0 || pressesOf(news) > 0)
        endFree();
}

Result Game::fly(const Input::News& news, float seconds)
{
    const Settings::Mouse& mouse = m_views.settings().mouse;
    FreeCamera::Flight flight;
    if (m_flies) {
        flight.way = news.way;
        flight.fast = news.fast;
        flight.right = news.right;
        flight.ahead = news.ahead;
        flight.closer = news.holds || mouse.button == 0 ? news.wheel : 0;
        flight.asBefore = news.middleClick;
    }
    Result result;
    result.pose = m_free.update(seconds, flight, m_speed, mouse, m_car);
    result.changed = true;
    result.inside = result.tailHidden = m_free.isCarried();
    return result;
}

/// All its keys, or only how fast it is.
Hint Game::hint(bool isWhole) const
{
    const Settings& settings = m_views.settings();
    const auto key = [](int code) {
        const Hint::Mouse button = code == 0 ? Hint::Mouse::Any : code == VK_LBUTTON ? Hint::Mouse::Left : code == VK_RBUTTON ? Hint::Mouse::Right : Hint::Mouse::None;
        return Hint::Press{button == Hint::Mouse::None ? keyName(code) : "", button};
    };
    const Hint::Press wheel{"", Hint::Mouse::Wheel}, look = key(settings.mouse.button);
    const auto& keys = settings.free.keys;
    const std::string speed = std::format("fly speed: {:.{}f} m/s", m_speed, m_speed < 9.95f ? 1 : 0);

    Hint hint;
    hint.title = "Free camera";
    if (isWhole)
        hint.rows = {{{key(keys[kAhead]), key(keys[kToLeft]), key(keys[kBack]), key(keys[kToRight])}, "fly"},
                     {{key(keys[kUpwards]), key(keys[kDownwards])}, "up, down"},
                     {{key(settings.free.fast)}, "faster"}};
    hint.rows.push_back({{key(VK_MENU), wheel}, speed});
    if (isWhole)
        for (const Hint::Row& row : {Hint::Row{{look}, "look around"}, Hint::Row{{look, wheel}, "zoom"},
                                     Hint::Row{{key(settings.free.hud)}, "HUD off, on"}, Hint::Row{{key(settings.key)}, "back to the car"}})
            hint.rows.push_back(row);
    return hint;
}

/// Nothing of it is there while the displays are hidden: then the player wants the picture alone.
void Game::showHint()
{
    if (!m_flies || m_wantsNoDisplays) {
        m_painter.show({}, 0);
        return;
    }
    const Clock::time_point time = Clock::now();
    const float whole = m_views.settings().free.hint ? shownOf(time - m_begun, kHintSeconds) : 0;
    const float speed = shownOf(time - m_speedChanged, kSpeedSeconds);
    const bool isWhole = whole > 0;
    m_painter.show(whole > 0 || speed > 0 ? hint(isWhole) : Hint(), isWhole ? whole : speed);
}

// ---- the photo mode ----

/// It begins where the player was looking from. In the car, and after the free camera, no walls are in its way: it wouldn't
/// come out of its place otherwise.
void Game::onPhotoMode(blur::Cameras& cameras)
{
    m_photo = cameras.photo;
    m_photoIsFree = false;
    if (m_photo == nullptr || m_vehicle == nullptr || !m_lastIsOurs)
        return;
    m_photoIsFree = m_isFree || m_inside;
    if (m_isFree && !m_inside) // it stands in the world, and there nothing goes by
        m_photo->drive = {};
    m_photo->position = m_photo->lastPosition = m_lastPose.position;
    m_photo->turn = m_photo->withoutShaking = m_photo->lastTurn = quaternionOf(m_lastPose.axes);
    m_photo->fieldOfView = m_photo->lastFieldOfView = m_lastPose.fieldOfView;
}

bool Game::onPhotoStep(blur::PhotoCamera& photo)
{
    if (!isFree(photo))
        return false;
    const int steps = std::max(1, *reinterpret_cast<const int*>(blur::address::kPhotoSteps));
    const float share = isInCar(photo.position, m_car) ? kPhotoInCar : 1;
    photo.position = photo.position + photo.velocity * (share * kPhotoSeconds / static_cast<float>(steps));
    photo.velocity = {};
    photo.contacts = 0;
    photo.middle = photo.position;
    return true;
}

/// The mouse looks around here as well, and its wheel zooms.
void Game::lookInPhotoMode(blur::PhotoCamera& photo)
{
    const Settings::Mouse& mouse = m_views.settings().mouse;
    const Input::News news = m_input.take();
    if (news.right != 0 || news.ahead != 0) {
        const float step = kMouseStep * mouse.sensitivity, up = (mouse.invertY ? -news.ahead : news.ahead) * step;
        const Axes turned = axesOf(photo.turn).turnedAround(kUp, news.right * step);
        const Axes tilted = turned.turnedAround(turned.right, -up);
        photo.turn = photo.withoutShaking = quaternionOf(tilted.up.y > 0.05f ? tilted : turned); // not over the top
    }
    if (news.holds || mouse.button == 0)
        photo.fieldOfView *= std::pow(kZoom, news.wheel); // the game keeps it within its limits
    if (m_photoIsFree) {
        const bool inCar = isInCar(photo.position, m_car);
        photo.nearBorder = inCar ? kNearInside : 0;
        hideDriver(inCar && isAtHead(photo.position));
    }
}

// ---- the driver ----

/// The camera is where his head is, or where the player has put his seat.
bool Game::isAtHead(const Vec3& place) const
{
    const Vec3 seen = m_car.axes.toLocal(place - m_car.position);
    return m_car.eyes && std::min(length(seen - *m_car.eyes), length(seen - m_seat)) < kAtHead;
}

/// Leaves out of the driver what the settings say, or nothing. The game works out his skin for every picture, but not while the race
/// stands still; so the last one is changed, too.
void Game::hideDriver(bool isHidden)
{
    const Settings::Interior& shows = m_views.settings().interior;
    const unsigned parts = !isHidden ? 0u : (shows.showsHead ? 0u : blur::kHead) | (shows.showsArms ? 0u : blur::kArms) | (shows.showsBody ? 0u : blur::kBody);
    if (m_hidden.exchange(parts) == parts || m_photo == nullptr)
        return;
    const std::lock_guard lock(m_driverMutex);
    if (const blur::Skin* driver = m_driver; driver != nullptr && m_hasWholeDriver && driver->count == m_wholeDriver.size() && driver->bones != nullptr) {
        std::ranges::copy(m_wholeDriver, driver->bones);
        blur::hide(*driver, parts);
    }
}

void Game::onSkin(const blur::Skin& skin)
{
    if (&skin != m_driver)
        return;
    const std::lock_guard lock(m_driverMutex);
    m_hasWholeDriver = skin.count == m_wholeDriver.size() && skin.bones != nullptr;
    if (!m_hasWholeDriver)
        return;
    std::copy_n(skin.bones, m_wholeDriver.size(), m_wholeDriver.begin());
    if (const unsigned parts = m_hidden; parts != 0)
        blur::hide(skin, parts);
}

/// Once a second, where everything is: for finding out what is wrong.
void Game::trace(const blur::Feed& feed, const Result& result)
{
    if (m_last - m_traced < 1s)
        return;
    m_traced = m_last;
    const blur::Vehicle& vehicle = *m_vehicle;
    const Axes& car = m_car.axes;
    const auto fromCar = [&](const Vec3& place) { return car.toLocal(place - m_car.position); };
    const auto say = [](const Vec3& v) { return std::format("({:.2f} {:.2f} {:.2f})", v.x, v.y, v.z); };
    const Vec3 drawn = *reinterpret_cast<const Vec3*>(reinterpret_cast<const std::byte*>(&vehicle) + 0xF0);
    const Vec3 drawnForward = *reinterpret_cast<const Vec3*>(reinterpret_cast<const std::byte*>(&vehicle) + 0xE4);
    const Axes behind = axesOf(feed.behind->turn);
    info("{}: car {} drawn {} apart, its front {} apart; speed {}; game's camera {} looks {} at {:.0f} degrees; bonnet {}; shown {} looks {} at {:.0f}; game's view {}, driving {}{}",
         !m_isFree ? nameOf(m_views.view()) : m_free.isCarried() ? "free in the car" : "free", m_number, say(fromCar(drawn)), say(vehicle.forward - drawnForward),
         say(car.toLocal(m_car.velocity)), say(fromCar(feed.behind->position)), say(car.toLocal(behind.forward)), feed.behind->fieldOfView / kRadians,
         say(fromCar(feed.onBonnet != nullptr ? feed.onBonnet->position : Vec3{})), say(fromCar(result.pose.position)),
         say(car.toLocal(result.pose.axes.forward)), result.pose.fieldOfView / kRadians, feed.view, feed.mayChange, feed.isShown);
}

} // namespace camera
