#include "Mouse.hpp"

namespace camera {

void Mouse::hear(LPARAM lParam)
{
    RAWINPUT input;
    UINT size = sizeof(input);
    if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER)) == static_cast<UINT>(-1)
        || input.header.dwType != RIM_TYPEMOUSE)
        return;
    const RAWMOUSE& mouse = input.data.mouse;
    if ((mouse.usFlags & MOUSE_MOVE_ABSOLUTE) != 0) {
        if (m_hasPlace) {
            m_right += (mouse.lLastX - m_x) / 32;
            m_ahead -= (mouse.lLastY - m_y) / 32;
        }
        m_x = mouse.lLastX;
        m_y = mouse.lLastY;
        m_hasPlace = true;
    }
    else {
        m_right += mouse.lLastX;
        m_ahead -= mouse.lLastY; // Windows counts towards the player
    }
    if ((mouse.usButtonFlags & RI_MOUSE_WHEEL) != 0)
        m_wheel += static_cast<short>(mouse.usButtonData);
}

Mouse::Steps Mouse::take()
{
    return {static_cast<float>(m_right.exchange(0)), static_cast<float>(m_ahead.exchange(0)),
            static_cast<float>(m_wheel.exchange(0)) / WHEEL_DELTA};
}

} // namespace camera
