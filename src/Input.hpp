#pragma once
// What the player does with his keys and with the mouse. Windows tells the game's window about both, and the plugin reads along
// there. (The game has asked for every movement of the mouse itself: "raw input".)

#include "Keys.hpp"
#include "Settings.hpp"

#include <windows.h>

#include <array>
#include <bitset>
#include <cstddef>
#include <mutex>

namespace camera {

class Input {
public:
    void setKeys(const Settings& settings);

    /// Everything that Windows tells the game's window.
    void hear(UINT message, WPARAM wParam, LPARAM lParam);

    struct News {
        float right = 0;          ///< steps of the mouse that count
        float ahead = 0;          ///< ... away from the player
        float wheel = 0;          ///< notches
        bool holds = false;       ///< the button of the mouse is down
        bool middleClick = false; ///< the wheel was clicked
        Key::News key;            ///< the one for the views

        // For the free camera.
        int free = 0;        ///< presses of that key together with Shift
        Vec3 way;            ///< what the keys say: to the right, up and ahead, -1 to 1
        bool fast = false;
        int display = 0;     ///< presses of the key that hides the displays
        float speed = 0;     ///< notches of the wheel while Alt was down; they aren't in `wheel`

        /// For getting out and in, and for walking.
        struct Foot {
            int gets = 0, ridesAlong = 0, seats = 0; ///< presses of the key for that: alone, with Alt, with Shift
            int chauffeurs = 0;                      ///< ... and of the one that calls a driver
            int homes = 0;                           ///< ... and of the one that brings him back to his car
            float right = 0, ahead = 0;              ///< -1 to 1
            bool sprints = false, crouches = false;
            int jumps = 0;
        } foot;
    };
    /// What has happened since the last call.
    News take();

    /// Whose keys they are now. The game's: in a menu. The car's: only the one for getting out isn't; for a passenger there is one more, and
    /// in another car the one that brings him back to his own.
    enum class For { Game, Car, Passenger, OtherCar, FreeCamera, Foot };
    void setKeysFor(For who);
    /// Takes them out of what the game has read from the keyboard: one byte for each key, as DirectInput does it. A key that is still down
    /// when the car gets them back stays hidden until it comes up.
    void hideKeys(unsigned char* keys, std::size_t count);

private:
    void hearKey(int code, bool isDown, bool isRepeated, Key::Time time);
    void hearMouse(const RAWMOUSE& mouse, Key::Time time);
    bool isDown(int code) const;

    std::mutex m_mutex;
    Settings m_settings;
    Key m_key;
    bool m_holds = false, m_middleClick = false;
    int m_right = 0, m_ahead = 0, m_wheel = 0, m_speed = 0;
    int m_free = 0, m_display = 0, m_jumps = 0;
    int m_gets = 0, m_ridesAlong = 0, m_seats = 0, m_chauffeurs = 0, m_homes = 0;
    std::bitset<256> m_down;            ///< by the messages of Windows
    std::array<std::bitset<256>, 6> m_kept; ///< the keys that aren't for the game, for each For, by their numbers in DirectInput
    std::bitset<256> m_hidden;              ///< ... and those that it doesn't get to see at the moment
    For m_for = For::Game;
    bool m_hasPlace = false; ///< for mice that say where they are and not how far they moved, as in a remote session
    int m_x = 0, m_y = 0;
};

} // namespace camera
