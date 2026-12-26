#pragma once
// What the player does with the key for the camera and with the mouse. Windows tells the game's window about both, and the
// plugin reads along there. (The game has asked for every movement of the mouse itself: "raw input".)

#include "Keys.hpp"

#include <windows.h>

#include <mutex>

namespace camera {

class Input {
public:
    /// Virtual key codes of Windows: the key for the camera, which can be a button of the mouse, too, and the button of the
    /// mouse that has to be down for its movements to count. 0: they always do.
    void setKeys(int camera, int mouse);

    /// Everything that Windows tells the game's window.
    void hear(UINT message, WPARAM wParam, LPARAM lParam);

    struct News {
        float right = 0;          ///< steps of the mouse that count
        float ahead = 0;          ///< ... away from the player
        float wheel = 0;          ///< notches
        bool holds = false;       ///< the button of the mouse is down
        bool middleClick = false; ///< the wheel was clicked
        Key::News key;
    };
    /// What has happened since the last call.
    News take();

private:
    void hearMouse(const RAWMOUSE& mouse, Key::Time time);

    std::mutex m_mutex;
    int m_keyCode = 0, m_mouseCode = 0;
    Key m_key;
    bool m_holds = false, m_middleClick = false;
    int m_right = 0, m_ahead = 0, m_wheel = 0;
    bool m_hasPlace = false; ///< for mice that say where they are and not how far they moved, as in a remote session
    int m_x = 0, m_y = 0;
};

} // namespace camera
