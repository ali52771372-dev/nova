cmake_minimum_required(VERSION 3.21)
project(caspian-browser VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Qt 6.4 is the shell's target (Ubuntu 24.04 and Alpine 3.19+ ship 6.4 or newer).
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick Network)
find_package(Qt6 6.4 QUIET COMPONENTS Test)
qt_standard_project_setup(REQUIRES 6.4)

# The engine (litehtml + FreeType + HarfBuzz). No Qt in the engine itself.
add_subdirectory(../engine engine)

qt_add_executable(caspian-browser src/main.cpp src/browser.cpp src/browser.h)
qt_add_qml_module(caspian-browser
    URI caspianbrowser
    VERSION 1.0
    QML_FILES Main.qml)
target_link_libraries(caspian-browser PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network caspian_engine)

if(Qt6Test_FOUND)
    enable_testing()
    # Runs the browser against the local pages in tests/pages (see tests/README.md).
    qt_add_executable(test_browser tests/test_browser.cpp src/browser.cpp src/browser.h)
    target_link_libraries(test_browser PRIVATE Qt6::Test Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network caspian_engine)
    add_test(NAME browser COMMAND test_browser)
endif()
