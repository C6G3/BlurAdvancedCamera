#pragma once
// What the player does with the key for the camera and with the mouse. Windows tells the game's window about both, and the
// plugin reads along there. (The game has asked for every movement of the mouse itself: "raw input".)

#include "Keys.hpp"

#include <windows.h>

#include <mutex>

namespace camera {

class Input {
public:
    /// `key` is a virtual key code of Windows; it can be a button of the mouse, too.
    explicit Input(int key) : m_code(key) {}
    void setKey(int key);

    /// Everything that Windows tells the game's window.
    void hear(UINT message, WPARAM wParam, LPARAM lParam);

    struct News {
        float right = 0;          ///< steps of the mouse
        float ahead = 0;          ///< ... away from the player
        float wheel = 0;          ///< notches
        bool rightButton = false; ///< the mouse's right button was pressed
        Key::News key;
    };
    /// What has happened since the last call.
    News take();

private:
    void hearMouse(const RAWMOUSE& mouse, Key::Time time);

    int m_code;
    std::mutex m_mutex;
    Key m_key;
    int m_right = 0, m_ahead = 0, m_wheel = 0;
    bool m_rightButton = false;
    bool m_hasPlace = false; ///< for mice that say where they are and not how far they moved, as in a remote session
    int m_x = 0, m_y = 0;
};

} // namespace camera
