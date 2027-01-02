#include "Game.hpp"

#include "AddOn.hpp"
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
constexpr float kNearEyes = 0.07f;   ///< ... and on foot, in the walker's eyes: nearer than that is only his collar
constexpr auto kReading = 500ms;     ///< so often it looks whether the settings have changed
constexpr auto kPause = 1s;          ///< no picture for so long: there was a menu, and the key and the mouse were meant for that

constexpr float kLongest = 0.1f;     ///< seconds between two pictures of the free camera, at most: after a hitch it doesn't jump
constexpr float kFaster = 1.25f;     ///< times as fast for one notch of the wheel
constexpr float kZoom = 0.93f;       ///< of the photo mode, for one notch: so much of the view is left
constexpr float kPhotoSeconds = 1.0f / 30; ///< the photo mode moves its camera as if every picture took so long
constexpr float kPhotoInCar = 0.08f; ///< it is made for the street: so much of its speed is left between the seats
constexpr float kHintSeconds = 12, kSpeedSeconds = 2.5f, kSeatSeconds = 9, kNoSeconds = 5;

/// Races online go through the servers of others, who are strict about cheating, and nobody shall lose his account over this plugin. So one has
/// only the views there: nobody gets out, no computer drives for him, and the other players are told nothing. All of it is made for online as
/// well. Should the people of those servers agree, this is the only thing to change.
constexpr bool kTripsOnline = false;

constexpr float kNameHigh = 0.46f;       ///< metres above the neck: there his name begins
constexpr float kNameNear = 12, kNameFar = 70, kNameGone = 90; ///< metres: up to the first it is whole, farther away smaller, and then it goes

Pose poseOf(const blur::Camera& camera) { return {camera.position, axesOf(camera.turn), camera.fieldOfView}; }

Vec3 eyesOf(const blur::CarRecord& car)
{
    const float wheel = car.steeringWheel.x; // a few cars don't say where it is
    const float side = std::abs(wheel) > 0.1f ? wheel : car.rightHandDrive ? kHeadSide : -kHeadSide;
    return car.driver + Vec3{side, kEyesUp, kEyesForward};
}

/// "from your eyes, far, close", in the player's order.
std::string namesOf(const std::vector<Nearness>& all)
{
    std::string names;
    for (const Nearness one : all)
        names += (names.empty() ? "" : ", ") + std::string(one == Nearness::Eyes ? "from your eyes" : one == Nearness::Far ? "far" : "close");
    return names;
}

/// The name of a player as the game keeps it, for everything here.
std::string nameOf(const blur::NetPlayer& player)
{
    const std::u16string_view name(player.name, std::find(std::begin(player.name), std::end(player.name), u'\0') - std::begin(player.name));
    const auto* wide = reinterpret_cast<const wchar_t*>(name.data());
    const int length = static_cast<int>(name.size());
    std::string text(static_cast<std::size_t>(WideCharToMultiByte(CP_UTF8, 0, wide, length, nullptr, 0, nullptr, nullptr)), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, length, text.data(), static_cast<int>(text.size()), nullptr, nullptr);
    return text;
}

/// 0 to 1: how much there is to see of something that stays for so many seconds.
float shownOf(std::chrono::duration<float> since, float seconds)
{
    return std::clamp(std::min(since.count() / 0.2f, (seconds - since.count()) / 0.6f), 0.0f, 1.0f);
}

} // namespace

Game::Game(const SettingsFile& file)
    : m_file(file), m_views(file.load().value_or(Settings{}), [this](const Vec3& from, const Vec3& to) { return blur::freeWay(*m_vehicle, from, to); })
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
    if (const std::optional<Settings> settings = m_file.load()) {
        m_views.setSettings(*settings);
        useSettings();
    }
    if (m_vehicle != nullptr)
        meetCar();
}

/// The player has another car, or a race begins.
void Game::meetCar()
{
    m_number = m_vehicle->number;
    const blur::CarRecord* record = blur::recordOf(m_number);
    m_eyes = record != nullptr ? std::optional(eyesOf(*record)) : std::nullopt;
    m_seat = m_eyes.value_or(Vec3{});
    m_name = record != nullptr && record->picture != nullptr ? record->picture : "";
    m_views.setCar(m_file.loadCar(m_number), placesOfAddOn(m_number));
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
        return false;
    }
    if (feed != m_feed)
        m_showsCar = false;
    if (feed != m_feed || vehicle != m_vehicle || vehicle->number != m_number) { // another race, or another car
        m_isFree = false;
        m_feed = feed;
        m_vehicle = vehicle;
        meetCar();
        m_views.startOver();
    }
    return true;
}

/// The player has chosen another one than `before`.
void Game::rememberView(View before)
{
    if (m_views.view() == before || !m_views.settings().remember)
        return;
    m_file.saveLast(m_views.view());
    m_file.hasChanged(); // by the plugin itself, so there is nothing new in it
}

/// The game doesn't draw the player's car while it shows its camera on the bonnet. So behind the pictures of our own it has to show the other
/// one.
void Game::keepCarSeen()
{
    const bool isOurs = m_isFree || m_trip.isOnFoot() || m_views.view() != View::Normal;
    if (isOurs == m_showsCar)
        return;
    m_showsCar = isOurs;
    if (isOurs)
        m_gameView = m_feed->view;
    if (m_gameView != 0)
        blur::setView(*m_feed, isOurs ? 0 : m_gameView, 0);
}

/// How often the key for the views was pressed, also long, as long as nothing was moved with it.
int Game::pressesOf(const Input::News& news) { return news.key.presses + (news.key.letGo && !m_moved ? 1 : 0); }

/// The mouse looks around, and a click with its wheel looks ahead again. While the key is held, the same moves the camera
/// itself and puts it back. A press of the key shows the next view.
void Game::readInput(const Input::News& news)
{
    const bool wasMoving = m_moving;
    m_moving = m_playerDrives && news.key.held && m_views.view() != View::Normal;
    m_moved = m_moved && wasMoving;
    if (m_moving && (news.middleClick || news.right != 0 || news.ahead != 0 || news.wheel != 0)) {
        if (news.middleClick)
            m_views.moveBack();
        else
            m_views.move(m_car.isMirrored ? -news.right : news.right, news.ahead, news.wheel);
        m_moved = true;
    }
    if (!m_moving && m_moved) {
        m_file.saveCar(m_number, m_name, m_views.view(), m_views.own());
        m_file.hasChanged(); // see rememberView
    }
    if (!m_playerDrives || m_moving)
        return;

    if (news.middleClick)
        m_views.lookAhead();
    else if (!wasMoving)
        m_views.look(news.right, news.ahead, news.holds);
    for (int i = pressesOf(news); i > 0; --i) {
        const View before = m_views.view();
        m_views.next();
        rememberView(before);
    }
}

bool Game::onCameraButton(blur::Feed& feed)
{
    if (&feed != m_feed || !feed.mayChange || !feed.isShown)
        return false;
    const View before = m_views.view();
    const bool isOnFoot = m_trip.isOnFoot();
    if (!m_isFree && !isOnFoot && before == View::Normal && !m_views.settings().gameButton)
        return false; // it changes between its own two
    if (blur::cameraButtonPressed(feed)) {
        if (m_isFree)
            endFree();
        else if (isOnFoot)
            nextNearness();
        else if (m_views.settings().gameButton)
            m_views.next();
        else
            m_views.show(View::Normal);
        rememberView(before);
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

bool Game::usesInFree(int code) const
{
    const Settings::Free& free = m_views.settings().free;
    return m_isFree && (code == free.hud || code == free.fast || std::ranges::find(free.keys, code) != free.keys.end());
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
    if (m_eyes) {
        now.car.eyes = m_trip.eyesFrom(*m_eyes);
        now.car.isMirrored = m_trip.isMirrored(*m_eyes);
    }
    if (m_vehicle->motion != nullptr)
        now.car.velocity = *reinterpret_cast<const Vec3*>(m_vehicle->motion + blur::kSpeedInMotion);
    return now;
}

void Game::onDrivers()
{
    if (blur::Cameras* cameras = blur::camerasOfRace())
        m_isPrepared = prepare(*cameras);
}

/// First in every picture: what the player does, and where that brings him. His figure and the camera come after it, so they are always
/// together. False: there is no race.
bool Game::prepare(blur::Cameras& cameras)
{
    if (!meetFeed(cameras))
        return false;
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
    m_playerDrives = m_feed->mayChange && m_feed->isShown;
    m_news = m_input.take();
    m_seconds = std::min(std::chrono::duration<float>(passed).count(), kLongest);
    meetTrip(cameras, evenly(m_seconds));
    return true;
}

/// Pictures don't come evenly, and who runs would see everything near him tremble. So the steps are as long as they are on average, and what
/// that leaves over comes a little at a time.
float Game::evenly(float seconds)
{
    m_even = m_even > 0 ? m_even + (seconds - m_even) * 0.1f : seconds;
    m_late += seconds;
    const float step = std::clamp(m_even + (m_late - m_even) * 0.1f, 0.3f * m_even, 3 * m_even);
    m_late = std::clamp(m_late - step, -kLongest, kLongest);
    return step;
}

void Game::onCameras(blur::Cameras& cameras, float seconds)
{
    if (!(std::exchange(m_isPrepared, false) ? meetFeed(cameras) : prepare(cameras)))
        return;
    const Moment now = momentOf(*m_feed, seconds, m_playerDrives);
    m_car = now.car;
    const bool isOnFoot = m_trip.isOnFoot(), begins = !m_isFree && m_playerDrives && m_news.free % 2 != 0;
    if (m_isFree)
        readFreeInput(m_news);
    else if (!isOnFoot)
        readInput(m_news);
    else
        for (int i = pressesOf(m_news); i > 0; --i)
            nextNearness();

    Result result;
    if (m_trip.hasChanged()) { // the game's cameras have only just gone to the other car, so this picture stays as the last one was
        result.pose = m_lastPose;
        result.changed = true;
        result.inside = m_inside;
        result.tailHidden = m_tailHidden;
        m_cuts = true;
    }
    else if (!m_isFree) {
        if (isOnFoot)
            result = {.pose = m_trip.camera(), .changed = true};
        else
            result = m_views.update(now);
        result.cut = std::exchange(m_cuts, false) || result.cut;
        if (begins)
            beginFree(result.pose);
    }
    if (m_isFree)
        result = fly(m_news, m_seconds);
    keepCarSeen();
    if (m_feed->isShown || (!m_isFree && !isOnFoot))
        put(result);
    lightCabin(m_inside);
    showNames(m_lastPose, m_seconds);
    if (m_views.settings().trace)
        trace(*m_feed, result);
}

/// The player may get in or out. The camera stays as close to him as it was.
void Game::meetTrip(blur::Cameras& cameras, float seconds)
{
    const bool wasOnFoot = m_trip.isOnFoot();
    if (!wasOnFoot)
        m_trip.setNearness(nearnessOf(m_views.view()));
    m_staysInCar = blur::isOnline() && !kTripsOnline;
    const std::optional<Trip::Session> with = m_staysInCar ? std::nullopt : session();
    m_isTogether = with && !with->players.empty();
    const bool hears = m_isRace && m_playerDrives && !m_isFree;
    if (m_staysInCar && hears && (m_news.foot.gets > 0 || m_news.foot.ridesAlong > 0))
        m_refused = m_last;
    m_trip.update(cameras, seconds, m_news, hears && !m_staysInCar, m_views.settings(), *m_vehicle, m_eyes, with);
    const Nearness nearness = m_trip.nearness();
    if (!wasOnFoot || m_trip.isOnFoot() || nearness == nearnessOf(m_views.view()))
        return;
    const std::vector<View>& views = m_views.settings().order;
    const bool hasClose = std::ranges::find(views, View::Close) != views.end();
    m_views.show(nearness == Nearness::Eyes ? View::Interior : nearness == Nearness::Far ? View::Far : hasClose ? View::Close : View::Normal);
}

/// The other players of this race. Nothing: it is none with others, or this player wants to hear nothing of them.
std::optional<Trip::Session> Game::session() const
{
    const blur::NetSession* network = m_views.settings().players.together ? blur::netSession() : nullptr;
    const blur::Grid* grid = blur::grid();
    if (network == nullptr || grid == nullptr)
        return std::nullopt;
    Trip::Session session{.own = blur::ownNumber(*network), .players = {}};
    blur::forEachPlayer(*network, [&](const blur::NetPlayer& player) {
        if (!player.isElsewhere())
            return;
        for (std::uint32_t place = 0; place < std::min<std::uint32_t>(grid->count, static_cast<std::uint32_t>(std::size(grid->cars))); ++place)
            if (grid->cars[place].number == player.number && grid->cars[place].driver == blur::kOtherPc)
                session.players.push_back({player.number, place, nameOf(player)});
    });
    return session;
}

/// Says where the player is, to everybody who may want to know.
void Game::onNetwork(float seconds)
{
    const blur::NetSession* network = m_isTogether ? blur::netSession() : nullptr;
    const bool isHere = network != nullptr && m_vehicle != nullptr;
    const std::optional<Steering> steering = isHere ? m_trip.steering() : std::nullopt;
    m_talk.set(isHere ? m_trip.report(m_views.settings().players.lendCar) : std::nullopt, steering, steering ? m_trip.moverOf(steering->car) : std::uint8_t{0});
    m_talk.step(seconds, [network](std::span<const std::byte> message, std::optional<std::uint8_t> to) { // nobody: to all
        const std::uint8_t own = blur::ownNumber(*network);
        blur::forEachPlayer(*network, [&](blur::NetPlayer& player) {
            if (player.isElsewhere() && !player.isSecond && (!to || player.number == *to))
                blur::send(player, Talk::kKind, own, message);
        });
    });
}

bool Game::onMessage(const blur::NetMessage& message, std::uint8_t kind, std::uint8_t sender)
{
    if (kind != Talk::kKind)
        return false;
    if (const std::optional<Talk::Word> word = m_isTogether ? Talk::understand(blur::contentOf(message)) : std::nullopt)
        std::visit([&](const auto& what) { m_trip.others().hear(sender, word->count, what); }, word->what);
    return true;
}

/// Over the head of everybody who walks. Behind a wall it isn't there, and far away it goes.
void Game::showNames(const Pose& pose, float seconds)
{
    std::vector<Painter::Name> names;
    RECT size{};
    const bool shows = m_views.settings().players.names && m_isRace && !m_hidesDisplays && m_feed->isShown && GetClientRect(m_window, &size) && size.right > 0;
    const float upwards = 1 / std::tan(pose.fieldOfView / 2), sideways = shows ? upwards * static_cast<float>(size.bottom) / static_cast<float>(size.right) : 0;
    for (Others::One& one : m_trip.others().all()) {
        float wanted = 0;
        Vec3 seen;
        if (shows && one.isOnFoot()) {
            const Vec3 head = one.at + looking(one.yaw, 0).toWorld(neckOf(bonesOf(moving(one.movement)))) + kUp * kNameHigh;
            seen = pose.axes.toLocal(head - pose.position);
            const float away = length(seen);
            const bool isFree = seen.z > 0.3f && away < kNameGone && blur::freeWay(*m_vehicle, pose.position, head) > 0.97f;
            wanted = isFree ? std::clamp((kNameGone - away) / (kNameGone - kNameFar), 0.0f, 1.0f) : 0;
        }
        one.seen += (wanted - one.seen) * follow(seconds, 0.08f);
        if (one.seen > 0.02f && seen.z > 0.3f)
            names.push_back({one.name, seen.x / seen.z * sideways, seen.y / seen.z * upwards, std::clamp(std::sqrt(kNameNear / length(seen)), 0.55f, 1.0f), one.seen});
    }
    if (!names.empty())
        m_painter.begin();
    m_painter.showNames(std::move(names));
}

void Game::nextNearness() { m_trip.setNearness(nextOf(m_trip.nearness(), m_views.settings().order)); }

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
    if (result.inside && !m_isFree && !m_trip.hasChanged())
        m_seat = m_car.axes.toLocal(result.pose.position - m_car.position);
    const float nearest = hideFigure(result.pose.position, result.inside, m_isFree);
    if (nearest != 0 || m_nearest != 0)
        shown.nearBorder = nearest;
    m_nearest = nearest;
    m_lastPose = result.pose;
    m_lastIsOurs = result.changed;
    m_inside = result.inside;
    m_tailHidden = result.tailHidden;
}

void Game::onEveryPicture(blur::Cameras& cameras)
{
    const blur::Shown shown = blur::whatIsShown();
    if (shown == blur::Shown::Something) { // the race is over
        if (std::exchange(m_isFree, false))
            saveSpeed();
        m_trip.end(&cameras);
    }
    m_isRace = m_vehicle != nullptr && shown == blur::Shown::Race;
    using For = Input::For;
    m_input.setKeysFor(!m_isRace                    ? For::Game
                       : m_isFree                   ? For::FreeCamera
                       : m_trip.isOnFoot()          ? For::Foot
                       : !m_trip.isInOwnCar()       ? For::OtherCar
                       : m_trip.canHaveChauffeur() ? For::Passenger
                                                    : For::Car);
    if (const bool hides = m_isRace && m_isFree && m_wantsNoDisplays; hides != m_hidesDisplays) {
        m_hidesDisplays = hides;
        blur::showDisplays(!hides);
    }
    showHint();
    if (cameras.photo == nullptr)
        m_photo = nullptr;
    else if (cameras.photo == m_photo)
        lookInPhotoMode(*m_photo);
}

void Game::onMap(const blur::Map& map)
{
    const blur::Race* race = m_isRace && m_views.settings().foot.carOnMap ? blur::race() : nullptr;
    const std::optional<Trip::Apart> apart = race != nullptr && race->playerCount == 1 ? m_trip.apart() : std::nullopt; // with two pictures on the screen there are two maps
    if (!apart || map.player != 0 || map.metres <= 0)
        return;
    blur::turnArrow(map, apart->turned);
    const blur::OnPicture car = placeOn(map, blur::displayCamera(), apart->car);
    m_painter.begin();
    m_painter.showMark(car.x, car.y, map.solid);
}

// ---- the free camera ----

/// It begins at the picture that would have come next.
void Game::beginFree(const Pose& pose)
{
    m_isFree = true;
    m_wantsNoDisplays = false;
    m_begun = m_last;
    m_free.begin(pose, m_car);
}

void Game::endFree()
{
    m_isFree = false;
    m_cuts = true;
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
    m_file.hasChanged(); // see rememberView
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
    if (m_isRace) {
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

/// A key, or a button of the mouse. 0 is the mouse alone.
Hint::Press Game::pressOf(int code) const
{
    const Hint::Mouse button = code == 0 ? Hint::Mouse::Any : code == VK_LBUTTON ? Hint::Mouse::Left : code == VK_RBUTTON ? Hint::Mouse::Right : Hint::Mouse::None;
    return {button == Hint::Mouse::None ? keyName(code) : "", button};
}

/// All its keys, or only how fast it is.
Hint Game::hintOfFree(bool isWhole) const
{
    const Settings& settings = m_views.settings();
    const auto key = [this](int code) { return pressOf(code); };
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
                                     Hint::Row{{key(settings.free.hud)}, "HUD off, on"}, Hint::Row{{key(settings.key)}, m_trip.isOnFoot() ? "back to your feet" : "back to the car"}})
            hint.rows.push_back(row);
    return hint;
}

/// What one can do here: get into a car close by, take another seat, walk.
Hint Game::hintOfTrip(bool isWhole) const
{
    const Settings& settings = m_views.settings();
    const Settings::Foot& foot = settings.foot;
    const Hint::Press key = pressOf(foot.key), alt = pressOf(VK_MENU), shift = pressOf(VK_SHIFT);
    const Hint::Row home{{pressOf(foot.home)}, "back to your car, at once"};
    const auto titleOf = [](const Trip::Owner& owner, const char* otherwise) { return owner.name.empty() ? std::string(otherwise) : owner.name + "'s car"; };
    Hint hint;
    if (!m_trip.isOnFoot()) {
        const bool isAtWheel = m_trip.place() == Trip::Place::Wheel;
        hint.title = titleOf(m_trip.owner(), isAtWheel ? "Another car" : "Passenger");
        if (m_trip.canHaveChauffeur())
            hint.rows.push_back({{pressOf(foot.chauffeur)}, m_trip.hasChauffeur() ? "send the driver away" : "call a driver"});
        if (isAtWheel || m_trip.canDrive())
            hint.rows.push_back({{alt, key}, !isAtWheel ? "take the wheel" : m_trip.owner().isComputer ? "let its driver drive" : "to the seat beside it"});
        if (!isAtWheel)
            hint.rows.push_back({{shift, key}, "another seat"});
        hint.rows.push_back({{key}, "get out"});
        if (!m_trip.isInOwnCar())
            hint.rows.push_back(home);
        return hint;
    }
    hint.title = "On foot";
    if (const std::optional<Trip::Beside>& beside = m_trip.beside()) {
        hint.title = titleOf(beside->owner, beside->owner.isSelf ? "Your car" : "A car");
        if (beside->canDrive)
            hint.rows.push_back({{key}, "get in and drive"});
        hint.rows.push_back({{alt, key}, "get in as a passenger"});
    }
    if (isWhole) {
        const Hint::Press look = pressOf(foot.mouseAlone ? 0 : settings.mouse.button);
        for (const Hint::Row& row : {Hint::Row{{pressOf(foot.keys[kAhead]), pressOf(foot.keys[kToLeft]), pressOf(foot.keys[kBack]), pressOf(foot.keys[kToRight])}, "walk"},
                                     Hint::Row{{pressOf(foot.sprints)}, "sprint"}, Hint::Row{{pressOf(foot.crouches)}, "crouch"}, Hint::Row{{pressOf(foot.jumps)}, "jump"},
                                     Hint::Row{{look}, "look around"}, Hint::Row{{pressOf(settings.key)}, "camera: " + namesOf(nearnessesIn(settings.order))}})
            hint.rows.push_back(row);
        hint.rows.push_back(home);
        if (foot.carsStop && m_trip.hasComputers())
            hint.rows.push_back({{}, "Stand in the way of a car: it stops"});
    }
    return hint;
}

/// Nothing of it is there while the displays are hidden: then the player wants the picture alone.
void Game::showHint()
{
    const Clock::time_point time = Clock::now();
    float shown = 0;
    if (m_isRace && m_isFree && !m_wantsNoDisplays) {
        const float whole = m_views.settings().free.hint ? shownOf(time - m_begun, kHintSeconds) : 0;
        shown = whole > 0 ? whole : shownOf(time - m_speedChanged, kSpeedSeconds);
        if (shown > 0)
            m_hint = hintOfFree(whole > 0);
    }
    else if (m_isRace && !m_isFree && (m_trip.place() != Trip::Place::Wheel || !m_trip.isInOwnCar()) && m_views.settings().foot.hint) {
        const std::chrono::duration<float> since(m_trip.seconds());
        const float whole = shownOf(since, m_trip.isOnFoot() ? kHintSeconds : kSeatSeconds);
        shown = m_trip.beside() ? std::max(whole, 1.0f) : whole;
        if (shown > 0)
            m_hint = hintOfTrip(whole > 0);
    }
    else if (m_isRace && !m_isFree && m_staysInCar && !m_hidesDisplays) {
        shown = shownOf(time - m_refused, kNoSeconds);
        if (shown > 0)
            m_hint = {.title = "Online race", .rows = {{{}, "Getting out is switched off online"}}};
    }
    if (shown > 0)
        m_painter.begin();
    m_painter.show(m_hint, shown);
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
    m_photoIsFree = m_isFree || m_inside || m_trip.isOnFoot();
    if ((m_isFree && !m_inside) || m_trip.isOnFoot()) // it stands in the world, and there nothing goes by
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
    const bool isInside = isInCar(photo.position, m_car);
    if (m_photoIsFree)
        photo.nearBorder = hideFigure(photo.position, isInside, true);
    if (m_vehicle != nullptr)
        lightCabin(isInside);
}

// ---- the driver ----

/// The camera is at this place. Where the player's head is, there is only the camera: his figure isn't whole then, and other things may come
/// nearer than the game thinks. The answer is how near, or 0. `isFree`: the camera flies and is there only by chance.
float Game::hideFigure(const Vec3& place, bool isInside, bool isFree)
{
    unsigned parts = 0;
    float nearest = 0;
    if (m_trip.isOnFoot()) {
        const bool isAtEyes = m_trip.nearness() == Nearness::Eyes && length(place - m_trip.camera().position) < kAtHead;
        if (!isFree || isAtEyes)
            parts = m_trip.hiddenOnFoot();
        nearest = isAtEyes ? kNearEyes : 0;
    }
    else if (isInside) {
        const Vec3 seen = m_car.axes.toLocal(place - m_car.position); // the player may have moved his seat
        const bool isAtHead = m_car.eyes && std::min(length(seen - *m_car.eyes), length(seen - m_seat)) < kAtHead;
        const Settings::Interior& shows = m_views.settings().interior;
        if (!isFree || isAtHead)
            parts = (shows.showsHead ? 0u : blur::kHead) | (shows.showsArms ? 0u : blur::kArms) | (shows.showsBody ? 0u : blur::kBody);
        nearest = kNearInside;
    }
    m_trip.figures().hide(m_trip.seenFromInside(), parts);
    return nearest;
}

/// While the camera is in a car, the player doesn't see that car's own shadow: it would lie over the lower half of the cabin as well, and
/// make it black.
void Game::lightCabin(bool isInside)
{
    const auto now = isInside && !m_views.settings().interior.hasShadow ? std::optional(m_feed->vehicle) : std::nullopt;
    if (m_withoutShadow && m_withoutShadow != now)
        if (const blur::Vehicle* before = blur::vehicleOf(*m_withoutShadow))
            blur::showShadow(*before, true);
    if (now)
        blur::showShadow(*m_vehicle, false);
    m_withoutShadow = now;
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
         m_isFree ? (m_free.isCarried() ? "free in the car" : "free") : m_trip.isOnFoot() ? "on foot" : nameOf(m_views.view()), m_number, say(fromCar(drawn)), say(vehicle.forward - drawnForward),
         say(car.toLocal(m_car.velocity)), say(fromCar(feed.behind->position)), say(car.toLocal(behind.forward)), feed.behind->fieldOfView / kRadians,
         say(fromCar(feed.onBonnet != nullptr ? feed.onBonnet->position : Vec3{})), say(fromCar(result.pose.position)),
         say(car.toLocal(result.pose.axes.forward)), result.pose.fieldOfView / kRadians, feed.view, feed.mayChange, feed.isShown);
}

} // namespace camera
