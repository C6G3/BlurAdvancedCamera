#include "Game.hpp"

#include "Keys.hpp"
#include "Log.hpp"

namespace camera {
namespace {

using namespace std::chrono_literals;

/// The driver's figure sits 0.4 m beside the point the car gives for him. Its head turns 0.73 m above that and 0.22 m behind
/// it (the pose neutral_base of the game); the eyes are a little higher and further ahead.
constexpr float kHeadSide = 0.398f;
constexpr float kEyesUp = 0.83f, kEyesForward = -0.12f;

constexpr float kThickness = 0.2f;     ///< metres the camera keeps from walls: the game's own value
constexpr float kNearInside = 0.04f;   ///< in the car, things may be this near
constexpr auto kPause = 250ms;         ///< no picture for so long: there was a menu, and the mouse was meant for that
constexpr auto kHold = 350ms;          ///< the key held for so long moves the camera instead of changing it

Pose poseOf(const blur::Camera& camera) { return {camera.position, axesOf(camera.turn), camera.fieldOfView}; }

std::optional<Vec3> eyesOf(std::uint32_t number)
{
    const blur::CarRecord* car = blur::recordOf(number);
    if (car == nullptr)
        return std::nullopt;
    const float wheel = car->steeringWheel.x; // a few cars don't say where it is
    const float side = std::abs(wheel) > 0.1f ? wheel : car->rightHandDrive ? kHeadSide : -kHeadSide;
    return car->driver + Vec3{side, kEyesUp, kEyesForward};
}

bool gameIsInFront()
{
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

} // namespace

Game::Game(const SettingsFile& file)
    : m_file(file), m_views(file.load(), [this](const Vec3& from, const Vec3& to) { return freeWay(from, to); })
{
}

float Game::freeWay(const Vec3& from, const Vec3& to) const
{
    blur::Ray ray;
    ray.walls = blur::walls();
    return ray.walls != nullptr ? blur::freeWay(ray, from, to, kThickness) : 1.0f;
}

void Game::save() const
{
    const Settings& settings = m_views.settings();
    switch (m_views.view()) {
    case View::Interior: {
        const auto own = settings.interior.heads.find(m_number);
        m_file.saveHead(m_number, own != settings.interior.heads.end() ? std::optional(own->second) : std::nullopt);
        break;
    }
    case View::Far:
        m_file.saveBehind(View::Far, settings.far_);
        break;
    case View::Close:
        m_file.saveBehind(View::Close, settings.close);
        break;
    default:
        break;
    }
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
    if (m_views.settings().remember)
        m_file.saveLast(m_views.view());
}

/// A short press shows the next view. While the key is held, the mouse moves the camera; the right button undoes that.
void Game::readKey(bool playerDrives)
{
    const Clock::time_point now = Clock::now();
    const bool down = playerDrives && gameIsInFront() && isDown(m_views.settings().key);
    if (down && !m_down) {
        m_pressed = now;
        m_moving = false;
    }
    if (down && now - m_pressed > kHold && m_views.view() != View::Normal) {
        if (!m_moving)
            m_mouse.take();
        m_moving = true;
        if (isDown(VK_RBUTTON))
            m_views.moveBack();
    }
    if (!down && m_down && playerDrives) {
        if (m_moving)
            save();
        else {
            const View before = m_views.view();
            m_views.next();
            showOther(before);
        }
    }
    if (!down)
        m_moving = false;
    m_down = down;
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

void Game::onWindowMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_INPUT && GET_RAWINPUT_CODE_WPARAM(wParam) == RIM_INPUT) // not while another program is in front
        m_mouse.hear(lParam);
}

void Game::onCameras(blur::Cameras& cameras, float seconds)
{
    blur::Feed* feed = cameras.playerCount > 0 && cameras.players != nullptr ? cameras.players[0].feed : nullptr;
    const bool complete = feed != nullptr && feed->shown != nullptr && feed->behind != nullptr;
    const blur::Vehicle* vehicle = complete ? blur::vehicleOf(*feed) : nullptr;
    if (vehicle == nullptr) {
        m_feed = nullptr;
        m_vehicle = nullptr;
        return;
    }
    if (feed != m_feed || vehicle != m_vehicle || vehicle->number != m_number) { // another race, or another car
        m_feed = feed;
        m_vehicle = vehicle;
        m_number = vehicle->number;
        m_eyes = eyesOf(m_number);
        m_gameView = feed->view;
        m_views.startOver();
        if (m_views.view() != View::Normal && feed->view != 0)
            blur::setView(*feed, 0, 0);
    }

    const Clock::time_point time = Clock::now();
    if (time - m_last > kPause)
        m_mouse.take();
    m_last = time;

    const bool playerDrives = feed->mayChange && feed->isShown;
    readKey(playerDrives);
    const Mouse::Steps steps = m_mouse.take();
    if (m_moving)
        m_views.move(steps.right, steps.ahead, steps.wheel);
    else if (playerDrives)
        m_views.look(steps.right, steps.ahead);

    Moment now;
    now.seconds = seconds;
    now.shown = poseOf(*feed->shown);
    now.behind = poseOf(*feed->behind);
    now.onBonnet = feed->view != 0;
    now.stickRight = feed->stickRight;
    now.stickAhead = feed->stickAhead;
    now.playerDrives = playerDrives;
    now.car.number = m_number;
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
    if (result.inside || m_ownBorder) {
        shown.nearBorder = result.inside ? kNearInside : 0.0f;
        m_ownBorder = result.inside;
    }
    if (result.cut)
        blur::forgetMovement(shown);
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
