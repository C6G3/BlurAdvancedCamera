#pragma once
// Names of keys ("F5", "C", "NUMPAD3") and their Windows virtual key codes.

#include <string_view>

namespace camera {

/// 0 when there is no such key. Upper and lower case are the same.
int keyCode(std::string_view name);

/// Is the key down right now, whichever window it is meant for?
bool isDown(int code);

} // namespace camera
