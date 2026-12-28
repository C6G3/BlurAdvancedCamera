#include "Settings.hpp"

#include "Keys.hpp"
#include "Log.hpp"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cwchar>
#include <cwctype>
#include <format>
#include <fstream>
#include <iterator>
#include <string>
#include <type_traits>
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

/// The next line of a text, without its end. `at` goes on to the one after it.
std::string_view lineAt(std::string_view text, std::size_t& at)
{
    const std::size_t end = std::min(text.find('\n', at), text.size());
    std::string_view line = text.substr(at, end - at);
    at = std::min(end + 1, text.size());
    if (line.ends_with('\r'))
        line.remove_suffix(1);
    return line;
}

/// "Free" for a line [Free], and nothing for any other.
std::string_view sectionIn(std::string_view line)
{
    const std::size_t from = line.find_first_not_of(" \t");
    const std::size_t to = line.find(']');
    return from != std::string_view::npos && line[from] == '[' && to != std::string_view::npos ? line.substr(from + 1, to - from - 1) : std::string_view();
}

bool isSame(std::string_view a, std::string_view b)
{
    return std::ranges::equal(a, b, [](unsigned char c, unsigned char d) { return std::tolower(c) == std::tolower(d); });
}

bool hasSection(std::string_view text, std::string_view name)
{
    for (std::size_t at = 0; at < text.size();)
        if (const std::string_view section = sectionIn(lineAt(text, at)); !section.empty() && isSame(section, name))
            return true;
    return false;
}

/// Where the part begins that the plugin writes.
std::size_t placeOfCars(std::string_view text)
{
    for (std::size_t at = 0; at < text.size();) {
        const std::size_t begin = at;
        const std::string_view line = lineAt(text, at);
        if (line.starts_with("; ----") || isSame(sectionIn(line).substr(0, 4), "Car "))
            return begin;
    }
    return text.size();
}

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

std::string withMissingSections(std::string_view text, std::string_view complete)
{
    if (text.substr(0, 4).find('\0') != std::string_view::npos) // in two bytes per letter
        return std::string(text);
    const bool longEnds = text.find("\r\n") != std::string_view::npos;
    std::string missing;
    for (std::size_t at = 0; at < complete.size();) {
        const std::string_view name = sectionIn(lineAt(complete, at));
        if (name.empty() || isSame(name.substr(0, 4), "Car ") || hasSection(text, name))
            continue;
        // As far as its last value: what stands after that is about the next one.
        std::string all = "[" + std::string(name) + "]\n", block;
        for (std::size_t next = at; next < complete.size();) {
            const std::string_view line = lineAt(complete, next);
            if (!sectionIn(line).empty())
                break;
            all += std::string(line) + "\n";
            if (!line.empty() && line.front() != ';')
                block = all;
        }
        if (!block.empty())
            missing += block + "\n";
    }
    if (missing.empty())
        return std::string(text);
    if (longEnds)
        for (std::size_t at = 0; (at = missing.find('\n', at)) != std::string::npos; at += 2)
            missing.insert(at, 1, '\r');
    const std::size_t place = placeOfCars(text);
    const std::string_view before = text.substr(0, place), end = longEnds ? "\r\n" : "\n";
    std::string result(before);
    if (!before.empty() && !before.ends_with('\n'))
        result += end;
    if (!before.empty() && place == text.size())
        result += end;
    return result + missing + std::string(text.substr(place));
}

void SettingsFile::create(std::string_view text) const
{
    std::string there;
    if (std::error_code ignored; std::filesystem::exists(m_file, ignored)) {
        std::ifstream file(m_file, std::ios::binary);
        there.assign(std::istreambuf_iterator<char>(file), {});
        if (there.empty()) // the player wants it like that, or it can't be read
            return;
    }
    const std::string wanted = there.empty() ? std::string(text) : withMissingSections(there, text);
    if (wanted == there)
        return;
    const std::wstring fresh = m_file + L".new"; // first beside it, so that nothing in there gets lost halfway
    std::ofstream file(fresh, std::ios::binary);
    file.write(wanted.data(), static_cast<std::streamsize>(wanted.size()));
    file.close();
    if (!file || !MoveFileExW(fresh.c_str(), m_file.c_str(), MOVEFILE_REPLACE_EXISTING))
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
    settings.interior.hasShadow = yes(L"Interior", L"Shadow", settings.interior.hasShadow);

    const auto keyIn = [&text](const wchar_t* section, const wchar_t* key, int usual) {
        const std::vector<std::string> name = wordsOf(text(section, key));
        const int code = name.empty() ? usual : keyCode(name.front());
        if (code == 0)
            warning("[{}] {}={} is no key the plugin knows; {} it is", std::filesystem::path(section).string(), std::filesystem::path(key).string(), name.front(), keyName(usual));
        return code != 0 ? code : usual;
    };
    const auto keysIn = [&text](const wchar_t* section, auto& keys, std::string_view what) {
        const std::vector<std::string> names = wordsOf(text(section, L"Keys"));
        if (names.empty())
            return;
        std::remove_reference_t<decltype(keys)> given{};
        for (std::size_t i = 0; i < std::min(names.size(), given.size()); ++i)
            given[i] = keyCode(names[i]);
        if (names.size() == given.size() && std::ranges::find(given, 0) == given.end())
            keys = given;
        else
            warning("[{}] Keys has to be {} keys: {}. The usual ones it is", std::filesystem::path(section).string(), given.size(), what);
    };
    keysIn(L"Free", settings.free.keys, "ahead, back, left, right, up, down");
    settings.free.fast = keyIn(L"Free", L"Fast", settings.free.fast);
    settings.free.hud = keyIn(L"Free", L"Hud", settings.free.hud);
    settings.free.speed = number(L"Free", L"Speed", settings.free.speed, kSlowest, kFastest);
    settings.free.hint = yes(L"Free", L"Hint", settings.free.hint);

    settings.foot.key = keyIn(L"OnFoot", L"Key", settings.foot.key);
    settings.foot.chauffeur = keyIn(L"OnFoot", L"Chauffeur", settings.foot.chauffeur);
    settings.foot.home = keyIn(L"OnFoot", L"Home", settings.foot.home);
    keysIn(L"OnFoot", settings.foot.keys, "ahead, back, left, right");
    settings.foot.sprints = keyIn(L"OnFoot", L"Sprint", settings.foot.sprints);
    settings.foot.crouches = keyIn(L"OnFoot", L"Crouch", settings.foot.crouches);
    settings.foot.jumps = keyIn(L"OnFoot", L"Jump", settings.foot.jumps);
    settings.foot.walk = number(L"OnFoot", L"WalkSpeed", settings.foot.walk, 0.3f, 5);
    settings.foot.sprint = number(L"OnFoot", L"SprintSpeed", settings.foot.sprint, 0.5f, 12);
    settings.foot.mouseAlone = yes(L"OnFoot", L"MouseAlone", settings.foot.mouseAlone);
    settings.foot.carsStop = yes(L"OnFoot", L"CarsStop", settings.foot.carsStop);
    settings.foot.carOnMap = yes(L"OnFoot", L"CarOnMap", settings.foot.carOnMap);
    settings.foot.hint = yes(L"OnFoot", L"Hint", settings.foot.hint);

    settings.players.together = yes(L"Players", L"Together", settings.players.together);
    settings.players.lendCar = yes(L"Players", L"LendCar", settings.players.lendCar);
    settings.players.names = yes(L"Players", L"Names", settings.players.names);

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

void SettingsFile::saveSpeed(float speed) const
{
    const std::wstring value = std::format(L"{:.1f}", speed);
    write(L"Free", L"Speed", &value);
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
