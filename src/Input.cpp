#include "Input.hpp"

#include <utility>

namespace camera {
namespace {

struct Button {
    int code;
    USHORT down, up;
};

constexpr Button kButtons[] = {
    {VK_MBUTTON, RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_UP},
    {VK_XBUTTON1, RI_MOUSE_BUTTON_4_DOWN, RI_MOUSE_BUTTON_4_UP},
    {VK_XBUTTON2, RI_MOUSE_BUTTON_5_DOWN, RI_MOUSE_BUTTON_5_UP},
};

} // namespace

void Input::setKey(int key)
{
    const std::lock_guard lock(m_mutex);
    if (key == m_code)
        return;
    m_code = key;
    m_key.forget();
}

void Input::hear(UINT message, WPARAM wParam, LPARAM lParam)
{
    const std::lock_guard lock(m_mutex);
    const auto time = static_cast<Key::Time>(GetMessageTime());
    const bool ours = static_cast<int>(wParam) == m_code;
    switch (message) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (ours && (HIWORD(lParam) & KF_REPEAT) == 0)
            m_key.press(time);
        break;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (ours)
            m_key.release(time);
        break;
    case WM_KILLFOCUS: // from now on, nobody says when the key comes up
        m_key.forget();
        break;
    case WM_INPUT: {
        if (GET_RAWINPUT_CODE_WPARAM(wParam) != RIM_INPUT) // another program is in front
            break;
        RAWINPUT input;
        UINT size = sizeof(input);
        const UINT read = GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER));
        if (read != static_cast<UINT>(-1) && input.header.dwType == RIM_TYPEMOUSE)
            hearMouse(input.data.mouse, time);
        break;
    }
    default:
        break;
    }
}

void Input::hearMouse(const RAWMOUSE& mouse, Key::Time time)
{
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
    if ((mouse.usButtonFlags & RI_MOUSE_RIGHT_BUTTON_DOWN) != 0)
        m_rightButton = true;
    for (const Button& button : kButtons) {
        if (button.code != m_code)
            continue;
        if ((mouse.usButtonFlags & button.down) != 0)
            m_key.press(time);
        if ((mouse.usButtonFlags & button.up) != 0)
            m_key.release(time);
    }
}

Input::News Input::take()
{
    const std::lock_guard lock(m_mutex);
    News news;
    news.right = static_cast<float>(std::exchange(m_right, 0));
    news.ahead = static_cast<float>(std::exchange(m_ahead, 0));
    news.wheel = static_cast<float>(std::exchange(m_wheel, 0)) / WHEEL_DELTA;
    news.rightButton = std::exchange(m_rightButton, false);
    news.key = m_key.take(GetTickCount());
    return news;
}

} // namespace camera
