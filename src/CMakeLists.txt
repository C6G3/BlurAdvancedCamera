# Everything but the plugin's start, so that the tests can use it too.
add_library(advanced_camera STATIC
    Game.cpp
    GameCheck.cpp
    Guard.cpp
    Input.cpp
    Keys.cpp
    Log.cpp
    Settings.cpp
    Views.cpp)
target_link_libraries(advanced_camera PUBLIC project_options minhook user32)

add_library(BlurAdvancedCamera MODULE Plugin.cpp plugin.rc)
target_link_libraries(BlurAdvancedCamera PRIVATE advanced_camera)
configure_file(version.h.in version.h @ONLY)
target_include_directories(BlurAdvancedCamera PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
# The settings are a part of the resource file: build it again when they change.
set_source_files_properties(plugin.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/BlurAdvancedCamera.ini")
set_target_properties(BlurAdvancedCamera PROPERTIES SUFFIX ".asi")
