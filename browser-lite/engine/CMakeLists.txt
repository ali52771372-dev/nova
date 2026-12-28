cmake_minimum_required(VERSION 3.21)
project(caspian-browser-engine VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# litehtml (BSD-3-Clause), pinned to the commit the engine was built against.
set(LITEHTML_ENABLE_LINT OFF CACHE BOOL "" FORCE)
include(FetchContent)
FetchContent_Declare(litehtml
    GIT_REPOSITORY https://github.com/litehtml/litehtml.git
    GIT_TAG        13a32c7e366eb5cabf024e831be34b4047003777)
FetchContent_MakeAvailable(litehtml)

find_package(PkgConfig REQUIRED)
pkg_check_modules(FREETYPE REQUIRED IMPORTED_TARGET freetype2)
pkg_check_modules(HARFBUZZ REQUIRED IMPORTED_TARGET harfbuzz)

add_library(caspian_engine STATIC src/engine.cpp)
target_include_directories(caspian_engine PUBLIC include)
target_link_libraries(caspian_engine PUBLIC litehtml PkgConfig::FREETYPE PkgConfig::HARFBUZZ)

add_executable(caspian-render tools/caspian-render.cpp)
target_link_libraries(caspian-render PRIVATE caspian_engine)

enable_testing()
add_executable(test_engine tests/test_engine.cpp)
target_link_libraries(test_engine PRIVATE caspian_engine)
if(CASPIAN_TEST_FONT)
    add_test(NAME engine COMMAND test_engine ${CASPIAN_TEST_FONT})
endif()
