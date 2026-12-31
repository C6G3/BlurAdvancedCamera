#pragma once
// Connects the views with the running game: reads the cameras and the car out of its memory, listens to the keys and the
// mouse, and puts the picture back.

#include "FreeCamera.hpp"
#include "Input.hpp"
#include "Painter.hpp"
#include "Settings.hpp"
#include "Talk.hpp"
#include "Trip.hpp"
#include "Views.hpp"
#include "game/Cameras.hpp"
#include "game/Map.hpp"
#include "game/Network.hpp"

#include <atomic>
#include <chrono>

namespace camera {

class Game {
public:
    explicit Game(const SettingsFile& file);

    /// The cars have moved for the next picture; now the figures of the drivers come, and then the cameras.
    void onDrivers();

    /// The game has moved its cameras for the next picture.
    void onCameras(blur::Cameras& cameras, float seconds);

    /// Comes for every picture after that, also while the race stands still.
    void onEveryPicture(blur::Cameras& cameras);

    /// The game asks whether its own button for the camera was pressed. True: the plugin has taken care of it.
    bool onCameraButton(blur::Feed& feed);

    /// True: the game shall hear nothing of it.
    bool onWindowMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    /// The game has read the keyboard: one byte for each key.
    void onKeyboard(unsigned char* keys, std::size_t count) { m_input.hideKeys(keys, count); }

    /// The photo mode has begun, with a camera of its own.
    void onPhotoMode(blur::Cameras& cameras);
    /// That camera goes one step. True: it has done so already, and nothing is in its way.
    bool onPhotoStep(blur::PhotoCamera& photo);
    bool isFree(const blur::PhotoCamera& photo) const { return &photo == m_photo && m_photoIsFree; }

    /// About the picture of the first player: see Result.
    bool isInside() const { return m_inside; }
    bool isTailHidden() const { return m_tailHidden; }

    // See Figures and Trip.
    void onSkin(const blur::Skin& skin) { m_trip.figures().onSkin(skin); }
    const blur::Message* onTellCar(const blur::Vehicle& vehicle, const blur::Message* message, blur::Controls& told) { return m_trip.onTellCar(vehicle, message, told); }
    bool isWaiting(std::uint32_t car) const { return m_trip.isWaiting(car); }

    /// Where the power-ups are at the bottom left of the screen: PowerUpDisplay::place.x.
    float sideOfPowerUps() const;

    /// The game draws the round map of its display.
    void onMap(const blur::Map& map);
    /// Whoever walks sees less of the world there: otherwise he would hardly move.
    bool isMapClose() const { return m_isRace && m_trip.isOnFoot() && m_views.settings().foot.carOnMap; }

    /// The network's turn in this picture, in a race with others.
    void onNetwork(float seconds);
    /// A message has come from another player. True: it was for the plugin.
    bool onMessage(const blur::NetMessage& message, std::uint8_t kind, std::uint8_t sender);

    /// Whether the free camera is there and this key, a virtual key code of Windows, has something to do in it.
    bool usesInFree(int code) const;

    /// The player doesn't see what the game writes on the picture.
    bool hidesDisplays() const { return m_hidesDisplays; }

private:
    using Clock = std::chrono::steady_clock;

    void useSettings();
    void readSettings();
    void meetCar();
    bool meetFeed(const blur::Cameras& cameras);
    bool prepare(blur::Cameras& cameras);
    float evenly(float seconds);
    Moment momentOf(const blur::Feed& feed, float seconds, bool playerDrives) const;
    void readInput(const Input::News& news);
    int pressesOf(const Input::News& news);
    void rememberView(View before);
    void keepCarSeen();
    void put(const Result& result);
    void trace(const blur::Feed& feed, const Result& result);

    void beginFree(const Pose& pose);
    void endFree();
    void readFreeInput(const Input::News& news);
    Result fly(const Input::News& news, float seconds);
    void saveSpeed();
    void meetTrip(blur::Cameras& cameras, float seconds);
    std::optional<Trip::Session> session() const;
    void showNames(const Pose& pose, float seconds);
    void nextNearness();

    Hint::Press pressOf(int code) const;
    Hint hintOfFree(bool isWhole) const;
    Hint hintOfTrip(bool isWhole) const;
    void showHint();

    void lookInPhotoMode(blur::PhotoCamera& photo);
    float hideFigure(const Vec3& place, bool isInside, bool isFree);
    void lightCabin(bool isInside);

    SettingsFile m_file;
    Views m_views;
    Input m_input;
    Painter m_painter;
    Trip m_trip;
    Talk m_talk;
    bool m_isTogether = false; ///< there are others in this race, and the player wants them to see him
    bool m_staysInCar = false; ///< the race is online: see kTripsOnline

    blur::Feed* m_feed = nullptr;             ///< the first player's
    const blur::Vehicle* m_vehicle = nullptr; ///< his car in this race
    std::uint32_t m_number = 0;
    std::string m_name;
    std::optional<Vec3> m_eyes;
    Vec3 m_seat;                 ///< where the view from inside was, seen from the car
    Car m_car;                   ///< the same car in the last picture
    bool m_showsCar = false;     ///< the game has to draw it, because the picture is one of ours
    int m_gameView = 0;          ///< which of its two cameras the game showed before that
    std::optional<std::uint32_t> m_withoutShadow; ///< the car whose shadow the player doesn't see now, see lightCabin()
    std::atomic<bool> m_inside = false, m_tailHidden = false;
    std::atomic<HWND> m_window = nullptr;
    bool m_moving = false; ///< the player holds the key, so that he can move the camera with the mouse
    bool m_moved = false;  ///< ... and has done so
    Pose m_lastPose;       ///< the picture before
    bool m_lastIsOurs = false;
    float m_nearest = 0;   ///< ... and what was nearer than this wasn't drawn. 0: as the game has it

    FreeCamera m_free;
    bool m_isFree = false;
    bool m_isRace = false;           ///< the player's keys are for the race, not for a menu
    bool m_cuts = false;             ///< it has ended, so the next picture has nothing to do with the last one
    float m_speed = 0;               ///< of the free camera, metres per second
    bool m_wantsNoDisplays = false;  ///< the player has hidden them
    std::atomic<bool> m_hidesDisplays = false;
    Clock::time_point m_begun{}, m_speedChanged{}; ///< the free camera, and how fast it is
    Hint m_hint;                     ///< the last one that was shown: it goes away softly

    blur::PhotoCamera* m_photo = nullptr;
    bool m_photoIsFree = false; ///< it has begun in the car or with the free camera: walls don't count

    // What prepare() has found out for this picture.
    bool m_isPrepared = false;
    Input::News m_news;
    bool m_playerDrives = false; ///< it isn't a scene of the game's own
    float m_seconds = 0;         ///< since the picture before. Slow motion is only for the cars
    float m_even = 0, m_late = 0; ///< see evenly()

    Clock::time_point m_last{}; ///< when the last picture was
    Clock::time_point m_refused{}; ///< when he wanted to get out and couldn't, because he is online
    Clock::time_point m_read{}; ///< when the settings were looked at
    Clock::time_point m_traced{};
};

} // namespace camera
