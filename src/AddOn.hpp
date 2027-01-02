#pragma once
// An add-on car can say itself where the cameras are in it. Another plugin, BlurAddOns (0.11 or newer), knows its files, whether the add-on is a folder or
// a single one.

#include "Settings.hpp"

#include <cstdint>

namespace camera {

/// Nothing is set when it says nothing, or when the car is one of the game's own.
Places placesOfAddOn(std::uint32_t car);

} // namespace camera
