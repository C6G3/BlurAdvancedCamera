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

/// While Windows tells the window about something: was this key down when it happened?
bool wasDown(int code) { return (GetKeyState(code) & 0x8000) != 0; }

/// Adds the numbers that DirectInput gives to a key. Left and right Shift, Ctrl and Alt are one key here and two there.
void addNumbers(int code, std::bitset<256>& numbers)
{
    const auto add = [&numbers](int one) {
        const UINT place = MapVirtualKeyW(one, MAPVK_VK_TO_VSC_EX);
        if (place != 0)
            numbers.set((place & 0x7F) | ((place & 0xFF00) != 0 ? 0x80 : 0));
        return place & 0x7F;
    };
    constexpr int kAlsoOnNumberPad[] = {VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_HOME, VK_END, VK_PRIOR, VK_NEXT, VK_INSERT, VK_DELETE};
    switch (code) {
    case VK_SHIFT: add(VK_LSHIFT), add(VK_RSHIFT); break;
    case VK_CONTROL: add(VK_LCONTROL), add(VK_RCONTROL); break;
    case VK_MENU: add(VK_LMENU), add(VK_RMENU); break;
    default:
        if (const UINT place = add(code); std::ranges::find(kAlsoOnNumberPad, code) != std::end(kAlsoOnNumberPad))
            numbers.set(place | 0x80); // Windows only gives the number of the one there
    }
}

} // namespace

void Input::setKeys(const Settings& settings)
{
    const std::lock_guard lock(m_mutex);
    if (settings.key != m_settings.key)
        m_key.forget();
    if (settings.mouse.button != m_settings.mouse.button)
        m_holds = false;
    m_settings = settings;
    m_flying.reset();
    for (const int code : settings.free.keys)
        addNumbers(code, m_flying);
    addNumbers(settings.free.fast, m_flying);
    addNumbers(settings.free.hud, m_flying);
}

void Input::hear(UINT message, WPARAM wParam, LPARAM lParam)
{
    const std::lock_guard lock(m_mutex);
    const auto time = static_cast<Key::Time>(GetMessageTime());
    switch (message) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        hearKey(static_cast<int>(wParam), true, (HIWORD(lParam) & KF_REPEAT) != 0, time);
        break;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        hearKey(static_cast<int>(wParam), false, false, time);
        break;
    case WM_KILLFOCUS: // from now on, nobody says when something comes up
        m_key.forget();
        m_holds = false;
        m_down.reset();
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

/// A key, or a button of the mouse that stands for one.
void Input::hearKey(int code, bool isDown, bool isRepeated, Key::Time time)
{
    if (code > 0 && code < static_cast<int>(m_down.size()))
        m_down.set(code, isDown);
    if (isRepeated)
        return;
    if (code == m_settings.key) {
        if (!isDown)
            m_key.release(time);
        else if (wasDown(VK_SHIFT))
            ++m_free;
        else
            m_key.press(time);
    }
    else if (code == m_settings.free.hud && isDown)
        ++m_display;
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

    const auto [down, up] = changeOf(m_settings.mouse.button, mouse);
    m_holds = m_holds || down;
    if (m_holds || m_settings.mouse.button == 0) {
        m_right += right;
        m_ahead += ahead;
    }
    m_holds = m_holds && !up;

    if ((mouse.usButtonFlags & RI_MOUSE_WHEEL) != 0)
        (wasDown(VK_MENU) ? m_speed : m_wheel) += static_cast<short>(mouse.usButtonData);
    for (const Button& button : kButtons) {
        const auto [comesDown, goesUp] = changeOf(button.code, mouse);
        if (comesDown)
            hearKey(button.code, true, false, time);
        if (goesUp)
            hearKey(button.code, false, false, time);
    }
    if (m_settings.key != VK_MBUTTON && changeOf(VK_MBUTTON, mouse).first)
        m_middleClick = true;
}

/// Both have to say so: messages can get lost to another window, and Windows itself doesn't know for whom the key is.
bool Input::isDown(int code) const { return m_down.test(code & 0xFF) && (GetAsyncKeyState(code) & 0x8000) != 0; }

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

    const auto way = [this](Way one, Way other) { return (isDown(m_settings.free.keys[one]) ? 1.0f : 0.0f) - (isDown(m_settings.free.keys[other]) ? 1.0f : 0.0f); };
    news.free = std::exchange(m_free, 0);
    news.way = {way(kToRight, kToLeft), way(kUpwards, kDownwards), way(kAhead, kBack)};
    news.fast = isDown(m_settings.free.fast);
    news.display = std::exchange(m_display, 0);
    news.speed = static_cast<float>(std::exchange(m_speed, 0)) / WHEEL_DELTA;
    return news;
}

void Input::setFlying(bool flies)
{
    const std::lock_guard lock(m_mutex);
    m_flies = flies;
}

void Input::hideKeys(unsigned char* keys, std::size_t count)
{
    constexpr unsigned char kDown = 0x80;
    const std::lock_guard lock(m_mutex);
    for (std::size_t i = 0; i < std::min(count, m_hidden.size()); ++i) {
        const bool isDown = (keys[i] & kDown) != 0;
        m_hidden.set(i, isDown && ((m_flies && m_flying.test(i)) || m_hidden.test(i)));
        if (m_hidden.test(i))
            keys[i] = 0;
    }
}

} // namespace camera
