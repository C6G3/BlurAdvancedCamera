#include "Input.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace camera {
namespace {

struct Button {
    int code;
    USHORT down, up;
};

constexpr Button kButtons[] = {
    {VK_LBUTTON, RI_MOUSE_LEFT_BUTTON_DOWN, RI_MOUSE_LEFT_BUTTON_UP},
    {VK_RBUTTON, RI_MOUSE_RIGHT_BUTTON_DOWN, RI_MOUSE_RIGHT_BUTTON_UP},
    {VK_MBUTTON, RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_UP},
    {VK_XBUTTON1, RI_MOUSE_BUTTON_4_DOWN, RI_MOUSE_BUTTON_4_UP},
    {VK_XBUTTON2, RI_MOUSE_BUTTON_5_DOWN, RI_MOUSE_BUTTON_5_UP},
};

/// What happens to a button of the mouse in one message: comes it down, does it go up?
std::pair<bool, bool> changeOf(int code, const RAWMOUSE& mouse)
{
    const auto* button = std::ranges::find(kButtons, code, &Button::code);
    if (button == std::end(kButtons))
        return {false, false};
    return {(mouse.usButtonFlags & button->down) != 0, (mouse.usButtonFlags & button->up) != 0};
}

} // namespace

void Input::setKeys(int camera, int mouse)
{
    const std::lock_guard lock(m_mutex);
    if (std::exchange(m_keyCode, camera) != camera)
        m_key.forget();
    if (std::exchange(m_mouseCode, mouse) != mouse)
        m_holds = false;
}

void Input::hear(UINT message, WPARAM wParam, LPARAM lParam)
{
    const std::lock_guard lock(m_mutex);
    const auto time = static_cast<Key::Time>(GetMessageTime());
    const bool ours = static_cast<int>(wParam) == m_keyCode;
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
    case WM_KILLFOCUS: // from now on, nobody says when something comes up
        m_key.forget();
        m_holds = false;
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
    int right = mouse.lLastX, ahead = -mouse.lLastY; // Windows counts towards the player
    if ((mouse.usFlags & MOUSE_MOVE_ABSOLUTE) != 0) {
        right = m_hasPlace ? (mouse.lLastX - m_x) / 32 : 0;
        ahead = m_hasPlace ? (m_y - mouse.lLastY) / 32 : 0;
        m_x = mouse.lLastX;
        m_y = mouse.lLastY;
        m_hasPlace = true;
    }

    const auto [down, up] = changeOf(m_mouseCode, mouse);
    m_holds = m_holds || down;
    if (m_holds || m_mouseCode == 0) {
        m_right += right;
        m_ahead += ahead;
    }
    m_holds = m_holds && !up;

    if ((mouse.usButtonFlags & RI_MOUSE_WHEEL) != 0)
        m_wheel += static_cast<short>(mouse.usButtonData);
    const auto [keyDown, keyUp] = changeOf(m_keyCode, mouse);
    if (keyDown)
        m_key.press(time);
    if (keyUp)
        m_key.release(time);
    if (m_keyCode != VK_MBUTTON && changeOf(VK_MBUTTON, mouse).first)
        m_middleClick = true;
}

Input::News Input::take()
{
    const std::lock_guard lock(m_mutex);
    News news;
    news.right = static_cast<float>(std::exchange(m_right, 0));
    news.ahead = static_cast<float>(std::exchange(m_ahead, 0));
    news.wheel = static_cast<float>(std::exchange(m_wheel, 0)) / WHEEL_DELTA;
    news.holds = m_holds;
    news.middleClick = std::exchange(m_middleClick, false);
    news.key = m_key.take(GetTickCount());
    return news;
}

} // namespace camera
