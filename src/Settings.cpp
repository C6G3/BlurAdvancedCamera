#include "Settings.hpp"

#include "Keys.hpp"
#include "Log.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <exception>
#include <format>
#include <iterator>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace camera {
namespace {

using settings::Group;
using settings::Node;

constexpr std::pair<View, std::string_view> kNames[] = {
    {View::Normal, "normal"}, {View::Interior, "interior"}, {View::Far, "far"}, {View::Close, "close"}};

void complain(const std::string& problem) { warning("{}, {}.", kSettingsFile, problem); }

View viewIn(const std::string& name)
{
    const auto* const found = std::ranges::find(kNames, settings::lettersOf(name), &std::pair<View, std::string_view>::second);
    if (found == std::end(kNames))
        throw std::runtime_error(std::format("there is no view \"{}\", only interior, far, normal and close", name));
    return found->first;
}

int keyIn(const std::string& name)
{
    const int code = keyCode(name);
    if (code == 0)
        throw std::runtime_error(std::format("there is no key \"{}\"", name));
    return code;
}
void readKey(Group& from, std::string_view name, int& key)
{
    from.with(name, [&](const Node& node) { key = keyIn(settings::textIn(node)); });
}
template <std::size_t Count>
void readKeys(Group& from, std::string_view name, std::array<int, Count>& keys)
{
    from.with(name, [&](const Node& node) {
        const std::vector<std::string> names = settings::textsIn(node);
        if (names.size() != Count)
            throw std::runtime_error(std::format("it should be {} keys in [ ]", Count));
        std::array<int, Count> given{};
        std::ranges::transform(names, given.begin(), &keyIn);
        keys = given;
    });
}

int mouseButtonIn(const Node& node)
{
    constexpr std::pair<std::string_view, int> kButtons[] = {{"none", 0}, {"left", VK_LBUTTON}, {"right", VK_RBUTTON}, {"mouse4", VK_XBUTTON1}, {"mouse5", VK_XBUTTON2}};
    const std::string name = settings::textIn(node);
    const auto* const found = std::ranges::find(kButtons, settings::lettersOf(name), &std::pair<std::string_view, int>::first);
    if (found == std::end(kButtons))
        throw std::runtime_error(std::format("there is no button \"{}\" of the mouse, only right, left, MOUSE4, MOUSE5 and none", name));
    return found->second;
}

/// Where the driver's eyes are: to the right, up, forward. Farther than that nobody moves them.
std::optional<Vec3> eyesIn(Group& interior)
{
    std::optional<Vec3> eyes;
    interior.readNumbers<3>("eyes", eyes, -100, 100, [](const std::array<float, 3>& place) {
        return Vec3{std::clamp(place[0], -1.0f, 1.0f), std::clamp(place[1], -1.0f, 1.0f), std::clamp(place[2], -1.0f, 1.0f)};
    });
    return eyes;
}

Settings::Behind withinReach(const Settings::Behind& behind) { return {std::clamp(behind.distance, 0.3f, 4.0f), std::clamp(behind.height, -1.0f, 4.0f)}; }

/// A camera behind the car. Nothing when nobody says where it is.
std::optional<Settings::Behind> behindIn(Group& from, std::string_view name, Settings::Behind usual)
{
    Group group = from.group(name);
    group.read("distance", usual.distance, 0, 100);
    group.read("height", usual.height, -100, 100);
    group.finish();
    return group.isThere() ? std::optional(withinReach(usual)) : std::nullopt;
}

/// `group`: of one car.
Places placesOf(Group& group)
{
    static const Settings s_usual;
    Places places;
    Group interior = group.group("interior");
    places.interior = eyesIn(interior);
    interior.finish();
    places.far_ = behindIn(group, "far", s_usual.far_);
    places.close = behindIn(group, "close", s_usual.close);
    return places;
}

void readViews(Group group, Settings& all)
{
    readKey(group, "key", all.key);
    group.with("order", [&](const Node& node) {
        std::vector<View> order;
        for (const std::string& name : settings::textsIn(node))
            if (const View view = viewIn(name); std::ranges::find(order, view) == order.end())
                order.push_back(view);
        if (!order.empty())
            all.order = std::move(order);
    });
    group.read("game_button", all.gameButton);
    group.read("remember", all.remember);
    group.with("last", [&](const Node& node) { all.last = viewIn(settings::textIn(node)); });
    if (std::ranges::find(all.order, all.last) == all.order.end())
        all.last = View::Normal;
    group.read("trace", all.trace);
    group.finish();
}

void readMouse(Group group, Settings::Mouse& mouse)
{
    group.read("look_around", mouse.looksAround);
    group.with("button", [&](const Node& node) { mouse.button = mouseButtonIn(node); });
    group.read("sensitivity", mouse.sensitivity, 0.05f, 20);
    group.read("invert_y", mouse.invertY);
    group.read("return_after", mouse.returnAfter, 0, 600);
    group.finish();
}

void readInterior(Group group, Settings::Interior& interior)
{
    group.read("field_of_view", interior.fieldOfView, 30, 120);
    interior.head = eyesIn(group).value_or(interior.head);
    group.read("head", interior.showsHead);
    group.read("arms", interior.showsArms);
    group.read("body", interior.showsBody);
    group.read("shadow", interior.hasShadow);
    group.finish();
}

void readFree(Group group, Settings::Free& free)
{
    readKeys(group, "keys", free.keys);
    readKey(group, "fast", free.fast);
    group.read("speed", free.speed, kSlowest, kFastest);
    readKey(group, "hud", free.hud);
    group.read("hint", free.hint);
    group.finish();
}

void readOnFoot(Group group, Settings::Foot& foot)
{
    readKey(group, "key", foot.key);
    readKey(group, "chauffeur", foot.chauffeur);
    readKey(group, "home", foot.home);
    readKeys(group, "keys", foot.keys);
    readKey(group, "sprint", foot.sprints);
    readKey(group, "crouch", foot.crouches);
    readKey(group, "jump", foot.jumps);
    group.read("walk_speed", foot.walk, 0.3f, 5);
    group.read("sprint_speed", foot.sprint, 0.5f, 12);
    group.read("mouse_alone", foot.mouseAlone);
    group.read("cars_stop", foot.carsStop);
    group.read("car_on_map", foot.carOnMap);
    group.read("hint", foot.hint);
    group.finish();
}

void readPlayers(Group group, Settings::Players& players)
{
    group.read("together", players.together);
    group.read("lend_car", players.lendCar);
    group.read("names", players.names);
    group.finish();
}

settings::Path placeOf(std::uint32_t car, std::initializer_list<std::string_view> more = {})
{
    settings::Path place{"cars", std::to_string(car)};
    place.insert(place.end(), more.begin(), more.end());
    return place;
}

} // namespace

std::string_view nameOf(View view)
{
    for (const auto& [known, name] : kNames)
        if (known == view)
            return name;
    return "normal";
}

Places placesIn(const std::optional<std::string>& json, const settings::Complain& complain)
{
    const std::optional<Node> tree = settings::read(json, complain);
    if (!tree)
        return {};
    Group file(&*tree, "", complain);
    const Places places = placesOf(file);
    file.finish();
    return places;
}

SettingsFile::SettingsFile(const std::filesystem::path& pluginFile) : m_file(std::filesystem::path(pluginFile).replace_extension(L".json")) { hasChanged(); }

void SettingsFile::create(std::string_view first) const
{
    if (!first.empty() && !settings::create(m_file, first, &complain))
        warning("The settings can't be written next to the plugin. Everything stays as it is at first.");
}

bool SettingsFile::hasChanged()
{
    std::error_code missing;
    const std::filesystem::file_time_type written = std::filesystem::last_write_time(m_file, missing);
    return !missing && std::exchange(m_written, written) != written;
}

std::optional<Node> SettingsFile::tree() const
{
    return settings::read(settings::contentOf(m_file), &complain);
}

std::optional<Settings> SettingsFile::load() const
{
    const std::optional<Node> all = tree();
    if (!all)
        return std::nullopt;
    Settings settings;
    const settings::Complain tell = &complain;
    Group file(&*all, "", tell);
    readViews(file.group("views"), settings);
    readMouse(file.group("mouse"), settings.mouse);
    settings.far_ = behindIn(file, "far", settings.far_).value_or(settings.far_);
    settings.close = behindIn(file, "close", settings.close).value_or(settings.close);
    readInterior(file.group("interior"), settings.interior);
    readFree(file.group("free"), settings.free);
    readOnFoot(file.group("on_foot"), settings.foot);
    readPlayers(file.group("lan"), settings.players);
    file.find("cars"); // loadCar()
    file.finish();
    return settings;
}

Places SettingsFile::loadCar(std::uint32_t number) const
{
    const std::optional<Node> all = tree();
    const Node* const there = all ? all->at(placeOf(number)) : nullptr;
    const settings::Complain tell = &complain;
    Group car(there, std::format("cars.{}", number), tell);
    car.find("name");
    const Places places = placesOf(car);
    car.finish();
    return places;
}

void SettingsFile::saveCar(std::uint32_t number, std::string_view name, View view, const Places& own) const
{
    const auto meters = [](float number) { return settings::jsonOf(number, 3); };
    const auto& behind = view == View::Far ? own.far_ : own.close;
    if (view == View::Interior ? own.interior.has_value() : behind.has_value()) {
        change(placeOf(number, {"name"}), settings::jsonOf(name));
        if (view == View::Interior)
            change(placeOf(number, {"interior", "eyes"}), std::format("[{}, {}, {}]", meters(own.interior->x), meters(own.interior->y), meters(own.interior->z)));
        else
            change(placeOf(number, {nameOf(view)}), std::format("{{ \"distance\": {}, \"height\": {} }}", meters(behind->distance), meters(behind->height)));
        return;
    }
    change(placeOf(number, {nameOf(view)}), std::nullopt);
    if (loadCar(number).isEmpty())
        change(placeOf(number), std::nullopt);
}

void SettingsFile::saveLast(View view) const { change({"views", "last"}, settings::jsonOf(nameOf(view))); }

void SettingsFile::saveSpeed(float speed) const { change({"free", "speed"}, settings::jsonOf(speed, 1)); }

void SettingsFile::change(const settings::Path& place, const std::optional<std::string>& value) const
{
    try {
        std::string before = settings::contentOf(m_file).value_or("");
        if (settings::trimmed(before).empty())
            before = "{}";
        const std::string after = value ? settings::withValue(before, place, *value) : settings::withoutValue(before, place);
        if (after != before && !settings::write(m_file, after))
            throw std::runtime_error("Windows doesn't let the plugin write there");
    } catch (const std::exception& error) {
        complain(std::format("what has changed can't be saved: {}", error.what()));
    }
}

} // namespace camera
