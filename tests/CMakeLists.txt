# Doesn't need Blur: the views and what the mouse does in them.
add_executable(views_test ViewsMain.cpp)
target_link_libraries(views_test PRIVATE advanced_camera)
add_test(NAME views COMMAND views_test)
