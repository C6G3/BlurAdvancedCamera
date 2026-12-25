#pragma once
// BlurAdvancedCamera.ini: what the player can choose, and what the plugin remembers for him.

#include "Math.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string_view>
#include <vector>

namespace camera {

enum class View {
    Normal,   ///< the game's own camera, whichever of its two the player has chosen
    Interior, ///< from the driver's eyes
    Far,
    Close,
};

std::string_view nameOf(View view);

struct Settings {
    int key = 'C'; ///< shows the next view: a virtual key code of Windows
    std::vector<View> order{View::Interior, View::Far, View::Normal, View::Close};
    bool gameButton = false; ///< the game's own button for the camera does the same as the key
    bool remember = true;    ///< start with the view that was used last
    View last = View::Normal;

    struct Mouse {
        bool looksAround = true;
        float sensitivity = 1; ///< 1: a tenth of a degree for every step the mouse reports
        bool invertY = false;
        float returnAfter = 2; ///< seconds without a movement until the view goes back; 0 never
    } mouse;

    /// A camera behind the car, made from the game's own.
    struct Behind {
        float distance; ///< 1 is as far away as the game's own camera
        float height;   ///< metres higher than that
    };
    Behind far_{1.6f, 0.15f};
    Behind close{0.62f, -0.1f};

    struct Interior {
        float fieldOfView = 70; ///< degrees
        Vec3 head;              ///< metres the driver's head is moved by: right, up, forward. For all cars
        std::map<std::uint32_t, Vec3> heads; ///< the same for one car each, by its number
    } interior;

    bool trace = false; ///< write once a second to the log where everything is
};

/// Reads the ini next to the plugin, and writes back what the player changes while he plays.
class SettingsFile {
public:
    explicit SettingsFile(const std::filesystem::path& pluginFile);

    Settings load() const;

    void saveLast(View view) const;
    void saveBehind(View view, const Settings::Behind& behind) const;
    void saveHead(std::uint32_t car, const std::optional<Vec3>& head) const;

private:
    void write(const wchar_t* section, const std::wstring& key, const std::wstring* value) const;

    std::wstring m_file;
};

} // namespace camera
