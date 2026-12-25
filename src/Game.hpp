#pragma once
// Connects the views with the running game: reads the cameras and the car out of its memory, listens to the key and the
// mouse, and puts the picture back.

#include "Mouse.hpp"
#include "Settings.hpp"
#include "Views.hpp"
#include "game/Cameras.hpp"

#include <chrono>

namespace camera {

class Game {
public:
    explicit Game(const SettingsFile& file);

    /// The game has moved its cameras for the next picture.
    void onCameras(blur::Cameras& cameras, float seconds);

    /// The game asks whether its own button for the camera was pressed. True: the plugin has taken care of it.
    bool onCameraButton(blur::Feed& feed);

    void onWindowMessage(UINT message, WPARAM wParam, LPARAM lParam);

private:
    void readKey(bool playerDrives);
    void showOther(View view);
    void save() const;
    float freeWay(const Vec3& from, const Vec3& to) const;
    void trace(const blur::Feed& feed, const blur::Vehicle& vehicle, const Result& result);

    SettingsFile m_file;
    Views m_views;
    Mouse m_mouse;

    blur::Feed* m_feed = nullptr;             ///< the first player's
    const blur::Vehicle* m_vehicle = nullptr; ///< his car in this race
    std::uint32_t m_number = 0;
    std::optional<Vec3> m_eyes;
    int m_gameView = 0;          ///< which of its two cameras the game showed before one of ours
    bool m_ownBorder = false;    ///< we have changed how near things are drawn

    using Clock = std::chrono::steady_clock;
    Clock::time_point m_last{};  ///< the picture before
    Clock::time_point m_pressed{}; ///< since when the key is down
    Clock::time_point m_traced{};
    bool m_down = false;
    bool m_moving = false; ///< the player holds the key and moves the camera with the mouse
};

} // namespace camera
