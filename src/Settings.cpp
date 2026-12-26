#include "Settings.hpp"

#include "Keys.hpp"
#include "Log.hpp"

#include <windows.h>

#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <format>
#include <fstream>
#include <string>
#include <utility>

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

std::wstring sectionOf(std::uint32_t car) { return std::format(L"Car {}", car); }

Vec3 withinReach(const Vec3& head) { return {std::clamp(head.x, -1.0f, 1.0f), std::clamp(head.y, -1.0f, 1.0f), std::clamp(head.z, -1.0f, 1.0f)}; }
Settings::Behind withinReach(const Settings::Behind& behind) { return {std::clamp(behind.distance, 0.3f, 4.0f), std::clamp(behind.height, -1.0f, 4.0f)}; }

std::optional<Vec3> headFrom(const std::wstring& text)
{
    Vec3 head;
    if (std::swscanf(text.c_str(), L"%f %f %f", &head.x, &head.y, &head.z) != 3 || !std::isfinite(head.x + head.y + head.z))
        return std::nullopt;
    return withinReach(head);
}

std::optional<Settings::Behind> behindFrom(const std::wstring& text)
{
    Settings::Behind behind{};
    if (std::swscanf(text.c_str(), L"%f %f", &behind.distance, &behind.height) != 2 || !std::isfinite(behind.distance + behind.height))
        return std::nullopt;
    return withinReach(behind);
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
    hasChanged();
}

void SettingsFile::create(std::string_view text) const
{
    std::error_code ignored;
    if (text.empty() || std::filesystem::exists(m_file, ignored))
        return;
    if (!std::ofstream(m_file, std::ios::binary).write(text.data(), static_cast<std::streamsize>(text.size())))
        warning("The settings can't be written next to the plugin. Everything stays as it is at first.");
}

bool SettingsFile::hasChanged()
{
    std::error_code missing;
    const std::filesystem::file_time_type written = std::filesystem::last_write_time(m_file, missing);
    return !missing && std::exchange(m_written, written) != written;
}

Settings SettingsFile::load() const
{
    const auto text = [this](const wchar_t* section, const wchar_t* key) { return read(section, key); };
    const auto number = [&text](const wchar_t* section, const wchar_t* key, float fallback, float least, float most) {
        const std::wstring value = text(section, key);
        wchar_t* end = nullptr;
        const float given = std::wcstof(value.c_str(), &end); // always with a point, whatever Windows is set to
        return end == value.c_str() || !std::isfinite(given) ? fallback : std::clamp(given, least, most);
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
    if (const std::vector<std::string> button = wordsOf(text(L"Mouse", L"Button")); !button.empty()) {
        constexpr std::pair<std::string_view, int> kButtons[] = {
            {"none", 0}, {"left", VK_LBUTTON}, {"right", VK_RBUTTON}, {"mouse4", VK_XBUTTON1}, {"mouse5", VK_XBUTTON2}};
        const auto* found = std::ranges::find(kButtons, button.front(), &std::pair<std::string_view, int>::first);
        if (found != std::end(kButtons))
            settings.mouse.button = found->second;
        else
            warning("[Mouse] Button={} is no button the plugin knows; the right one it is", button.front());
    }
    settings.mouse.sensitivity = number(L"Mouse", L"Sensitivity", settings.mouse.sensitivity, 0.05f, 20);
    settings.mouse.invertY = yes(L"Mouse", L"InvertY", settings.mouse.invertY);
    settings.mouse.returnAfter = number(L"Mouse", L"ReturnAfter", settings.mouse.returnAfter, 0, 600);

    const auto behind = [&number](const wchar_t* section, const Settings::Behind& usual) {
        return withinReach(Settings::Behind{number(section, L"Distance", usual.distance, 0, 100), number(section, L"Height", usual.height, -100, 100)});
    };
    settings.far_ = behind(L"Far", settings.far_);
    settings.close = behind(L"Close", settings.close);

    settings.interior.fieldOfView = number(L"Interior", L"FieldOfView", settings.interior.fieldOfView, 30, 120);
    settings.interior.head = {number(L"Interior", L"Right", 0, -1, 1), number(L"Interior", L"Up", 0, -1, 1), number(L"Interior", L"Forward", 0, -1, 1)};
    settings.interior.showsHead = yes(L"Interior", L"Head", settings.interior.showsHead);
    settings.interior.showsArms = yes(L"Interior", L"Arms", settings.interior.showsArms);
    settings.interior.showsBody = yes(L"Interior", L"Body", settings.interior.showsBody);
    settings.trace = yes(L"Views", L"Trace", settings.trace);
    return settings;
}

SettingsFile::Car SettingsFile::loadCar(std::uint32_t number) const
{
    const std::wstring section = sectionOf(number);
    Car car;
    car.own = {headFrom(read(section, L"Interior")), behindFrom(read(section, L"Far")), behindFrom(read(section, L"Close"))};
    car.addOn = {headFrom(read(section, L"AddOnInterior")), behindFrom(read(section, L"AddOnFar")), behindFrom(read(section, L"AddOnClose"))};
    return car;
}

void SettingsFile::saveCar(std::uint32_t number, std::string_view name, View view, const Places& own) const
{
    const wchar_t* key = view == View::Interior ? L"Interior" : view == View::Far ? L"Far" : L"Close";
    std::optional<std::wstring> value;
    if (view == View::Interior && own.interior)
        value = std::format(L"{:.3f} {:.3f} {:.3f}", own.interior->x, own.interior->y, own.interior->z);
    else if (const auto& behind = view == View::Far ? own.far_ : own.close; view != View::Interior && behind)
        value = std::format(L"{:.2f} {:.2f}", behind->distance, behind->height);

    const std::wstring section = sectionOf(number);
    if (value) {
        const std::wstring title(name.begin(), name.end());
        write(section, L"Name", &title);
        write(section, key, &*value);
        return;
    }
    write(section, key, nullptr);
    const auto isEmpty = [](const Places& places) { return !places.interior && !places.far_ && !places.close; };
    if (const Car left = loadCar(number); isEmpty(left.own) && isEmpty(left.addOn))
        write(section, nullptr, nullptr);
}

void SettingsFile::saveLast(View view) const
{
    const std::string_view name = nameOf(view);
    const std::wstring value(name.begin(), name.end());
    write(L"Views", L"Last", &value);
}

std::wstring SettingsFile::read(const std::wstring& section, const wchar_t* key) const
{
    wchar_t value[256] = L"";
    GetPrivateProfileStringW(section.c_str(), key, L"", value, static_cast<DWORD>(std::size(value)), m_file.c_str());
    return value;
}

/// Without a value the line goes away, without a key the whole section.
void SettingsFile::write(const std::wstring& section, const wchar_t* key, const std::wstring* value) const
{
    if (!WritePrivateProfileStringW(section.c_str(), key, value != nullptr ? value->c_str() : nullptr, m_file.c_str()))
        warning("The settings can't be saved (Windows says {})", GetLastError());
}

} // namespace camera
