#pragma once
// BlurAdvancedCamera.ini: what the player can choose, and what the plugin remembers for him.

#include "Math.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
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

inline constexpr float kMouseStep = 0.1f * kRadians; ///< a view turns so far for one step of the mouse
inline constexpr float kSlowest = 0.2f, kFastest = 300; ///< the free camera, metres per second

/// Which way a key flies the free camera.
enum Way { kAhead, kBack, kToLeft, kToRight, kUpwards, kDownwards, kWays };

struct Settings {
    int key = 'C'; ///< shows the next view: a virtual key code of Windows
    std::vector<View> order{View::Interior, View::Far, View::Normal, View::Close};
    bool gameButton = false; ///< the game's own button for the camera does the same as the key
    bool remember = true;    ///< start with the view that was used last
    View last = View::Normal;

    struct Mouse {
        bool looksAround = true;
        int button = 2; ///< has to be down for that, and for moving a camera: a virtual key code, 0 for none
        float sensitivity = 1; ///< 1: a tenth of a degree for every step the mouse reports
        bool invertY = false;
        float returnAfter = 2; ///< seconds after that until the view goes back; 0 never
    } mouse;

    /// A camera behind the car, made from the game's own.
    struct Behind {
        float distance; ///< 1 is as far away as the game's own camera
        float height;   ///< metres higher than that
    };
    Behind far_{1.6f, 0.15f};
    Behind close{0.74f, 0};

    struct Interior {
        float fieldOfView = 70; ///< degrees
        Vec3 head;              ///< metres the driver's head is moved by: right, up, forward
        bool showsHead = false, showsArms = true, showsBody = true; ///< of the driver in whose place one sits
        bool hasShadow = false; ///< the shadow below the car also falls into its cabin, as the game has it
    } interior;

    /// The free camera. Its keys are virtual key codes of Windows.
    struct Free {
        std::array<int, kWays> keys{'W', 'S', 'A', 'D', 'E', 'Q'}; ///< by Way
        int fast = 0x10;   ///< Shift
        int hud = 'H';     ///< hides what the game writes on the picture
        float speed = 0.9f; ///< metres per second
        bool hint = true;  ///< says at the beginning which keys there are
    } free;

    /// Outside of the car. Its keys are virtual key codes of Windows.
    struct Foot {
        int key = 'F';                                 ///< gets out and in. With Alt as a passenger, with Shift to another seat
        int chauffeur = 'G';                           ///< a computer drives his own car, or no longer, while he rides along
        int home = 0x09;                               ///< Tab: from anywhere to the wheel of his own car
        std::array<int, 4> keys{'W', 'S', 'A', 'D'};   ///< ahead, back, left, right: the first four of Way
        int sprints = 0x10, crouches = 0x11, jumps = 0x20; ///< Shift, Ctrl, Space
        float walk = 2.0f, sprint = 6.5f, crouch = 1.2f; ///< metres per second
        bool mouseAlone = false; ///< the mouse looks around without its button there
        bool carsStop = true;    ///< the computer's, for somebody in their way
        bool carOnMap = true;    ///< while he isn't in his own car, the map shows where it is
        bool hint = true;
    } foot;

    /// In a race with others.
    struct Players {
        bool together = true; ///< they see where he is, and he sees where they are
        bool lendCar = true;  ///< they may drive his car while he isn't at its wheel
        bool names = true;    ///< over the heads of those who walk
    } players;

    bool trace = false; ///< write once a second to the log where everything is
};

/// Where the cameras are in one car. What isn't set is as in every car.
struct Places {
    std::optional<Vec3> interior; ///< as Settings::Interior::head
    std::optional<Settings::Behind> far_, close;
};

/// Reads the ini next to the plugin, and writes back what the player changes while he plays. The file has a section for
/// every car whose cameras were moved, by the number of the car:
///
///   [Car 1824408423]
///   Name=chiron                        so that one knows which it is
///   Interior=0.000 0.050 0.120         the player has moved his head there
///   AddOnInterior=0.000 0.000 0.080    BlurAddOns writes these: the car is an add-on, and this came with it
class SettingsFile {
public:
    explicit SettingsFile(const std::filesystem::path& pluginFile);

    /// Writes the file with all its explanations, when there is none yet. It isn't in the zip of the plugin, because then an
    /// update would take everybody's places away. A file from an older version only gets the sections it hasn't got.
    void create(std::string_view text) const;
    Settings load() const;
    /// Has anybody written to the file since the last call, the plugin itself included?
    bool hasChanged();
    void saveLast(View view) const;
    void saveSpeed(float speed) const; ///< of the free camera

    struct Car {
        Places own;   ///< what the player has changed
        Places addOn; ///< what came with the car
    };
    Car loadCar(std::uint32_t number) const;
    /// Writes down where the player wants the camera of a view in this car. When `own` doesn't say, it goes back to where it was.
    void saveCar(std::uint32_t number, std::string_view name, View view, const Places& own) const;

private:
    std::wstring read(const std::wstring& section, const wchar_t* key) const;
    void write(const std::wstring& section, const wchar_t* key, const std::wstring* value) const;

    std::wstring m_file;
    std::filesystem::file_time_type m_written{};
};

/// The text of an ini, with the sections of `complete` that it hasn't got, except those of cars. They go in front of the first car,
/// so that what the plugin writes itself stays at the end.
std::string withMissingSections(std::string_view text, std::string_view complete);

} // namespace camera
