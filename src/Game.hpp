#pragma once
// Connects the views with the running game: reads the cameras and the car out of its memory, listens to the keys and the
// mouse, and puts the picture back.

#include "FreeCamera.hpp"
#include "Input.hpp"
#include "Painter.hpp"
#include "Settings.hpp"
#include "Views.hpp"
#include "game/Cameras.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <mutex>

namespace camera {

class Game {
public:
    explicit Game(const SettingsFile& file);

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

    /// The skin of a figure is ready for the next picture. Comes from several threads.
    void onSkin(const blur::Skin& skin);

    /// Where the power-ups are at the bottom left of the screen: PowerUpDisplay::place.x.
    float sideOfPowerUps() const;

    /// The player doesn't see what the game writes on the picture.
    bool hidesDisplays() const { return m_hidesDisplays; }

private:
    using Clock = std::chrono::steady_clock;

    void useSettings();
    void readSettings();
    void meetCar();
    bool meetFeed(const blur::Cameras& cameras);
    Moment momentOf(const blur::Feed& feed, float seconds, bool playerDrives) const;
    void readInput(const Input::News& news, bool playerDrives);
    int pressesOf(const Input::News& news);
    void showOther(View view);
    void put(const Result& result);
    void trace(const blur::Feed& feed, const Result& result);

    void beginFree(const Pose& pose);
    void endFree();
    void readFreeInput(const Input::News& news);
    Result fly(const Input::News& news, float seconds);
    void saveSpeed();
    Hint hint(bool isWhole) const;
    void showHint();

    void lookInPhotoMode(blur::PhotoCamera& photo);
    bool isAtHead(const Vec3& place) const;
    void hideDriver(bool isHidden);

    SettingsFile m_file;
    Views m_views;
    Input m_input;
    Painter m_painter;

    blur::Feed* m_feed = nullptr;             ///< the first player's
    const blur::Vehicle* m_vehicle = nullptr; ///< his car in this race
    std::uint32_t m_number = 0;
    std::string m_name;
    std::optional<Vec3> m_eyes;
    Car m_car;                   ///< the same car in the last picture
    int m_gameView = 0;          ///< which of its two cameras the game showed before one of ours
    std::atomic<bool> m_inside = false, m_tailHidden = false;
    std::atomic<HWND> m_window = nullptr;
    bool m_moving = false; ///< the player holds the key, so that he can move the camera with the mouse
    bool m_moved = false;  ///< ... and has done so
    Pose m_lastPose;       ///< the picture before
    bool m_lastIsOurs = false;

    // The driver in whose place the player looks out.
    std::atomic<const blur::Skin*> m_driver = nullptr;
    std::atomic<unsigned> m_hidden = 0; ///< what of him isn't shown: blur::Part
    Vec3 m_seat;                        ///< where the view from inside was, seen from the car
    std::mutex m_driverMutex;
    std::array<blur::Skin::Bone, blur::kDriverBones> m_wholeDriver{}; ///< as the game has made him
    bool m_hasWholeDriver = false;

    FreeCamera m_free;
    bool m_isFree = false;
    bool m_flies = false;            ///< ... and the player's keys are for it, not for a menu
    bool m_cuts = false;             ///< it has ended, so the next picture has nothing to do with the last one
    float m_speed = 0;               ///< of the free camera, metres per second
    bool m_wantsNoDisplays = false;  ///< the player has hidden them
    std::atomic<bool> m_hidesDisplays = false;
    Clock::time_point m_begun{}, m_speedChanged{}; ///< the free camera, and how fast it is

    blur::PhotoCamera* m_photo = nullptr;
    bool m_photoIsFree = false; ///< it has begun in the car or with the free camera: walls don't count

    Clock::time_point m_last{}; ///< when the last picture was
    Clock::time_point m_read{}; ///< when the settings were looked at
    Clock::time_point m_traced{};
};

} // namespace camera
