#pragma once
// Connects the views with the running game: reads the cameras and the car out of its memory, listens to the key and the
// mouse, and puts the picture back.

#include "Input.hpp"
#include "Settings.hpp"
#include "Views.hpp"
#include "game/Cameras.hpp"

#include <atomic>
#include <chrono>

namespace camera {

class Game {
public:
    explicit Game(const SettingsFile& file);

    /// The game has moved its cameras for the next picture.
    void onCameras(blur::Cameras& cameras, float seconds);

    /// The game asks whether its own button for the camera was pressed. True: the plugin has taken care of it.
    bool onCameraButton(blur::Feed& feed);

    void onWindowMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    /// About the picture of the first player: see Result.
    bool isInside() const { return m_inside; }
    bool isTailHidden() const { return m_tailHidden; }

    /// What to leave out of this figure, blur::Part: only the driver in whose place the player looks out misses something.
    /// Any thread may ask.
    unsigned hiddenOf(const blur::Skin* skin) const { return skin != nullptr && skin == m_driver ? m_hidden.load() : 0; }

    /// Where the power-ups are at the bottom left of the screen: PowerUpDisplay::place.x.
    float sideOfPowerUps() const;

private:
    void useSettings();
    void readSettings();
    void meetCar();
    void readInput(const Input::News& news, bool playerDrives);
    void showOther(View view);
    void trace(const blur::Feed& feed, const blur::Vehicle& vehicle, const Result& result);

    SettingsFile m_file;
    Views m_views;
    Input m_input;

    blur::Feed* m_feed = nullptr;             ///< the first player's
    const blur::Vehicle* m_vehicle = nullptr; ///< his car in this race
    std::uint32_t m_number = 0;
    std::string m_name;
    std::optional<Vec3> m_eyes;
    int m_gameView = 0;          ///< which of its two cameras the game showed before one of ours
    std::atomic<bool> m_inside = false, m_tailHidden = false;
    std::atomic<const blur::Skin*> m_driver = nullptr; ///< null while the player looks from outside
    std::atomic<unsigned> m_hidden = 0;                ///< what of him isn't shown: blur::Part
    std::atomic<HWND> m_window = nullptr;
    bool m_moving = false; ///< the player holds the key, so that he can move the camera with the mouse
    bool m_moved = false;  ///< ... and has done so
    Pose m_lastPose;       ///< the picture before

    using Clock = std::chrono::steady_clock;
    Clock::time_point m_last{}; ///< ... and when that was
    Clock::time_point m_read{}; ///< when the settings were looked at
    Clock::time_point m_traced{};
};

} // namespace camera
