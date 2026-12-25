#pragma once
// Listens to the mouse. The game asks Windows for every movement itself (raw input) and gets it with its window's messages;
// the plugin reads along there.

#include <windows.h>

#include <atomic>

namespace camera {

class Mouse {
public:
    struct Steps {
        float right = 0;
        float ahead = 0; ///< away from the player
        float wheel = 0; ///< notches
    };

    /// `lParam` of a WM_INPUT message.
    void hear(LPARAM lParam);

    /// What has come together since the last call.
    Steps take();

private:
    std::atomic<int> m_right = 0, m_ahead = 0, m_wheel = 0;
    bool m_hasPlace = false; ///< for mice that say where they are and not how far they moved, as in a remote session
    int m_x = 0, m_y = 0;
};

} // namespace camera
