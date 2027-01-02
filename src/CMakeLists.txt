# Everything but the plugin's start, so that the tests can use it too.
add_library(advanced_camera STATIC
    AddOn.cpp
    Body.cpp
    Figures.cpp
    FreeCamera.cpp
    Game.cpp
    GameCheck.cpp
    Guard.cpp
    Hint.cpp
    Input.cpp
    Keys.cpp
    Letters.cpp
    Log.cpp
    Mark.cpp
    Others.cpp
    Painter.cpp
    Settings.cpp
    Talk.cpp
    Trip.cpp
    Views.cpp
    Walker.cpp)
target_link_libraries(advanced_camera PUBLIC project_options minhook gdi32 user32)

add_library(BlurAdvancedCamera MODULE Plugin.cpp plugin.rc)
target_link_libraries(BlurAdvancedCamera PRIVATE advanced_camera)
configure_file(version.h.in version.h @ONLY)
target_include_directories(BlurAdvancedCamera PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
# The settings and the licences are a part of the resource file: build it again when they change.
file(GLOB licences CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/LICENSE" "${PROJECT_SOURCE_DIR}/third_party/*/LICENSE.txt")
set_source_files_properties(plugin.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/BlurAdvancedCamera.json;${licences}")
set_target_properties(BlurAdvancedCamera PROPERTIES SUFFIX ".asi")
