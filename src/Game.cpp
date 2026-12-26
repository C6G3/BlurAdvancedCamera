#include "Game.hpp"

#include "Log.hpp"

namespace camera {
namespace {

using namespace std::chrono_literals;

/// The driver's figure sits 0.4 m beside the point the car gives for him. Its head turns 0.73 m above that and 0.22 m behind
/// it (the pose neutral_base of the game); the eyes are higher and further ahead.
constexpr float kHeadSide = 0.398f;
constexpr float kEyesUp = 0.83f, kEyesForward = -0.05f;

constexpr float kNearInside = 0.04f; ///< in the car, things may be this near
constexpr auto kReading = 500ms;     ///< so often it looks whether the settings have changed
constexpr auto kPause = 1s;          ///< no picture for so long: there was a menu, and the key and the mouse were meant for that

Pose poseOf(const blur::Camera& camera) { return {camera.position, axesOf(camera.turn), camera.fieldOfView}; }

Vec3 eyesOf(const blur::CarRecord& car)
{
    const float wheel = car.steeringWheel.x; // a few cars don't say where it is
    const float side = std::abs(wheel) > 0.1f ? wheel : car.rightHandDrive ? kHeadSide : -kHeadSide;
    return car.driver + Vec3{side, kEyesUp, kEyesForward};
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
    m_input.setKeys(settings.key, settings.mouse.button);
    m_hidden = (settings.interior.showsHead ? 0u : blur::kHead) | (settings.interior.showsArms ? 0u : blur::kArms)
             | (settings.interior.showsBody ? 0u : blur::kBody);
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
    m_name = record != nullptr && record->picture != nullptr ? record->picture : "";
    const SettingsFile::Car car = m_file.loadCar(m_number);
    m_views.setCar(car.own, car.addOn);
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

/// The mouse looks around, and a click with its wheel looks ahead again. While the key is held, the same moves the camera
/// itself and puts it back. A press of the key shows the next view, also a long one, as long as nothing was moved.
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
    const int presses = news.key.presses + (news.key.letGo && !m_moved ? 1 : 0);
    for (int i = 0; i < presses; ++i) {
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
    if (before == View::Normal && !m_views.settings().gameButton)
        return false; // it changes between its own two
    if (blur::cameraButtonPressed(feed)) {
        if (m_views.settings().gameButton)
            m_views.next();
        else
            m_views.show(View::Normal);
        showOther(before);
    }
    return true;
}

void Game::onWindowMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    m_window = window;
    m_input.hear(message, wParam, lParam);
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

void Game::onCameras(blur::Cameras& cameras, float seconds)
{
    blur::Feed* feed = cameras.playerCount > 0 && cameras.players != nullptr ? cameras.players[0].feed : nullptr;
    const bool complete = feed != nullptr && feed->shown != nullptr && feed->behind != nullptr;
    const blur::Vehicle* vehicle = complete ? blur::vehicleOf(*feed) : nullptr;
    if (vehicle == nullptr) {
        m_feed = nullptr;
        m_vehicle = nullptr;
        m_inside = m_tailHidden = false;
        m_driver = nullptr;
        return;
    }
    if (feed != m_feed || vehicle != m_vehicle || vehicle->number != m_number) { // another race, or another car
        m_feed = feed;
        m_vehicle = vehicle;
        meetCar();
        m_gameView = feed->view;
        m_views.startOver();
        if (m_views.view() != View::Normal && feed->view != 0)
            blur::setView(*feed, 0, 0);
    }

    const Clock::time_point time = Clock::now();
    if (time - m_last > kPause)
        m_input.take();
    m_last = time;
    if (!m_moving && time - m_read > kReading) {
        m_read = time;
        if (m_file.hasChanged())
            readSettings();
    }

    const bool playerDrives = feed->mayChange && feed->isShown;
    readInput(m_input.take(), playerDrives);

    Moment now;
    now.seconds = seconds;
    now.shown = poseOf(*feed->shown);
    now.behind = poseOf(*feed->behind);
    now.onBonnet = feed->view != 0;
    now.stickRight = feed->stickRight;
    now.stickAhead = feed->stickAhead;
    now.playerDrives = playerDrives;
    now.car.position = vehicle->position;
    now.car.axes = {vehicle->right, vehicle->up, vehicle->forward};
    now.car.eyes = m_eyes;
    if (vehicle->motion != nullptr)
        now.car.speed = length(*reinterpret_cast<const Vec3*>(vehicle->motion + blur::kSpeedInMotion));

    const Result result = m_views.update(now);
    blur::Camera& shown = *feed->shown;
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
    m_lastPose = result.pose;
    m_inside = result.inside;
    m_tailHidden = result.tailHidden;
    m_driver = result.inside ? blur::driverOf(*vehicle) : nullptr;
    if (m_views.settings().trace)
        trace(*feed, *vehicle, result);
}

/// Once a second, where everything is: for finding out what is wrong.
void Game::trace(const blur::Feed& feed, const blur::Vehicle& vehicle, const Result& result)
{
    const Clock::time_point time = Clock::now();
    if (time - m_traced < 1s)
        return;
    m_traced = time;
    const Axes car{vehicle.right, vehicle.up, vehicle.forward};
    const auto fromCar = [&](const Vec3& place) { return car.toLocal(place - vehicle.position); };
    const auto say = [](const Vec3& v) { return std::format("({:.2f} {:.2f} {:.2f})", v.x, v.y, v.z); };
    const Vec3 drawn = *reinterpret_cast<const Vec3*>(reinterpret_cast<const std::byte*>(&vehicle) + 0xF0);
    const Vec3 drawnForward = *reinterpret_cast<const Vec3*>(reinterpret_cast<const std::byte*>(&vehicle) + 0xE4);
    const Vec3 speed = vehicle.motion != nullptr ? *reinterpret_cast<const Vec3*>(vehicle.motion + blur::kSpeedInMotion) : Vec3{};
    const Axes behind = axesOf(feed.behind->turn);
    info("{}: car {} drawn {} apart, its front {} apart; speed {}; game's camera {} looks {} at {:.0f} degrees; bonnet {}; shown {} looks {} at {:.0f}; game's view {}, driving {}{}",
         nameOf(m_views.view()), m_number, say(fromCar(drawn)), say(vehicle.forward - drawnForward), say(car.toLocal(speed)),
         say(fromCar(feed.behind->position)), say(car.toLocal(behind.forward)), feed.behind->fieldOfView / kRadians,
         say(fromCar(feed.onBonnet != nullptr ? feed.onBonnet->position : Vec3{})), say(fromCar(result.pose.position)),
         say(car.toLocal(result.pose.axes.forward)), result.pose.fieldOfView / kRadians, feed.view, feed.mayChange, feed.isShown);
}

} // namespace camera
