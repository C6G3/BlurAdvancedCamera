#pragma once
// The panel that says which keys there are. It looks like the boxes the game shows in a race. Everything is worked out in memory;
// Painter.cpp brings it to the screen.

#include <cstdint>
#include <string>
#include <vector>

namespace camera {

/// What stands on the panel.
struct Hint {
    enum class Mouse { None, Left, Right, Wheel, Any };
    /// Something to press: a key by its name, or something on the mouse.
    struct Press {
        std::string key; ///< UTF-8, as all texts here
        Mouse mouse = Mouse::None;

        friend bool operator==(const Press&, const Press&) = default;
    };
    struct Row {
        std::vector<Press> presses; ///< none: only a sentence
        std::string text;

        friend bool operator==(const Row&, const Row&) = default;
    };

    std::string title;
    std::vector<Row> rows;

    friend bool operator==(const Hint&, const Hint&) = default;
};

/// The colours are already multiplied with how solid they are.
struct Drawing {
    int width = 0, height = 0;
    std::vector<std::uint32_t> pixels; ///< alpha, red, green, blue, eight bits each
};

/// `scale` is how many pixels a pixel of a screen with 1080 lines gets.
Drawing draw(const Hint& hint, float scale);

} // namespace camera
