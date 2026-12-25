#include "Settings.hpp"

#include "Keys.hpp"
#include "Log.hpp"

#include <windows.h>

#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <format>
#include <string>

namespace camera {
namespace {

constexpr std::pair<View, std::string_view> kNames[] = {
    {View::Normal, "normal"}, {View::Interior, "interior"}, {View::Far, "far"}, {View::Close, "close"}};

std::optional<View> viewNamed(std::string_view name)
{
    for (const auto& [view, known] : kNames)
        if (known == name)
            return view;
    return std::nullopt;
}

/// The words between commas, in small letters.
std::vector<std::string> wordsOf(const std::wstring& text)
{
    std::vector<std::string> words(1);
    for (const wchar_t c : text) {
        if (c == L',')
            words.emplace_back();
        else if (c > L' ' && c < 127)
            words.back() += static_cast<char>(std::towlower(c));
    }
    std::erase_if(words, [](const std::string& word) { return word.empty(); });
    return words;
}

} // namespace

std::string_view nameOf(View view)
{
    for (const auto& [known, name] : kNames)
        if (known == view)
            return name;
    return "normal";
}

SettingsFile::SettingsFile(const std::filesystem::path& pluginFile)
    : m_file(std::filesystem::path(pluginFile).replace_extension(L".ini").wstring())
{
}

Settings SettingsFile::load() const
{
    const auto text = [this](const wchar_t* section, const wchar_t* key) {
        wchar_t value[256] = L"";
        GetPrivateProfileStringW(section, key, L"", value, static_cast<DWORD>(std::size(value)), m_file.c_str());
        return std::wstring(value);
    };
    const auto number = [&text](const wchar_t* section, const wchar_t* key, float fallback, float least, float most) {
        const std::wstring value = text(section, key);
        wchar_t* end = nullptr;
        const float read = std::wcstof(value.c_str(), &end); // always with a point, whatever Windows is set to
        return end == value.c_str() || !std::isfinite(read) ? fallback : std::clamp(read, least, most);
    };
    const auto yes = [&number](const wchar_t* section, const wchar_t* key, bool fallback) {
        return number(section, key, fallback ? 1.0f : 0.0f, 0, 1) >= 0.5f;
    };

    Settings settings;
    if (const std::vector<std::string> key = wordsOf(text(L"Views", L"Key")); !key.empty()) {
        if (const int code = keyCode(key.front()); code != 0)
            settings.key = code;
        else
            warning("[Views] Key={} is no key the plugin knows; C it is", key.front());
    }
    if (const std::vector<std::string> names = wordsOf(text(L"Views", L"Order")); !names.empty()) {
        std::vector<View> order;
        for (const std::string& name : names) {
            const std::optional<View> view = viewNamed(name);
            if (!view)
                warning("[Views] Order: there is no view \"{}\"", name);
            else if (std::ranges::find(order, *view) == order.end())
                order.push_back(*view);
        }
        if (!order.empty())
            settings.order = order;
    }
    settings.gameButton = yes(L"Views", L"GameButton", settings.gameButton);
    settings.remember = yes(L"Views", L"Remember", settings.remember);
    if (const std::vector<std::string> last = wordsOf(text(L"Views", L"Last")); !last.empty())
        settings.last = viewNamed(last.front()).value_or(View::Normal);
    if (std::ranges::find(settings.order, settings.last) == settings.order.end())
        settings.last = View::Normal;

    settings.mouse.looksAround = yes(L"Mouse", L"LookAround", settings.mouse.looksAround);
    settings.mouse.sensitivity = number(L"Mouse", L"Sensitivity", settings.mouse.sensitivity, 0.05f, 20);
    settings.mouse.invertY = yes(L"Mouse", L"InvertY", settings.mouse.invertY);
    settings.mouse.returnAfter = number(L"Mouse", L"ReturnAfter", settings.mouse.returnAfter, 0, 600);

    settings.far_ = {number(L"Far", L"Distance", settings.far_.distance, 0.3f, 4), number(L"Far", L"Height", settings.far_.height, -1, 4)};
    settings.close = {number(L"Close", L"Distance", settings.close.distance, 0.3f, 4), number(L"Close", L"Height", settings.close.height, -1, 4)};

    settings.interior.fieldOfView = number(L"Interior", L"FieldOfView", settings.interior.fieldOfView, 30, 120);
    settings.interior.head = {number(L"Interior", L"Right", 0, -1, 1), number(L"Interior", L"Up", 0, -1, 1), number(L"Interior", L"Forward", 0, -1, 1)};
    std::wstring keys(8192, L'\0');
    keys.resize(GetPrivateProfileStringW(L"Seats", nullptr, L"", keys.data(), static_cast<DWORD>(keys.size()), m_file.c_str()));
    for (std::size_t at = 0; at < keys.size();) {
        const std::wstring key = keys.c_str() + at;
        at += key.size() + 1;
        Vec3 head;
        if (!key.empty() && std::swscanf(text(L"Seats", key.c_str()).c_str(), L"%f %f %f", &head.x, &head.y, &head.z) == 3)
            settings.interior.heads[static_cast<std::uint32_t>(std::wcstoul(key.c_str(), nullptr, 10))] = head;
    }
    settings.trace = yes(L"Views", L"Trace", settings.trace);
    return settings;
}

void SettingsFile::write(const wchar_t* section, const std::wstring& key, const std::wstring* value) const
{
    if (!WritePrivateProfileStringW(section, key.c_str(), value != nullptr ? value->c_str() : nullptr, m_file.c_str()))
        warning("The settings can't be saved (Windows says {})", GetLastError());
}

void SettingsFile::saveLast(View view) const
{
    const std::string_view name = nameOf(view);
    const std::wstring value(name.begin(), name.end());
    write(L"Views", L"Last", &value);
}

void SettingsFile::saveBehind(View view, const Settings::Behind& behind) const
{
    const wchar_t* section = view == View::Far ? L"Far" : L"Close";
    const std::wstring distance = std::format(L"{:.2f}", behind.distance), height = std::format(L"{:.2f}", behind.height);
    write(section, L"Distance", &distance);
    write(section, L"Height", &height);
}

void SettingsFile::saveHead(std::uint32_t car, const std::optional<Vec3>& head) const
{
    const std::wstring key = std::to_wstring(car);
    if (!head)
        return write(L"Seats", key, nullptr);
    const std::wstring value = std::format(L"{:.3f} {:.3f} {:.3f}", head->x, head->y, head->z);
    write(L"Seats", key, &value);
}

} // namespace camera
