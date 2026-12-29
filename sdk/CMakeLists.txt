# Caspian SDK: app runner, QML library, `caspian` tool.
# Built with the shell, or alone on any Linux:
#   cmake -S sdk -B build-sdk && cmake --build build-sdk && sudo cmake --install build-sdk
cmake_minimum_required(VERSION 3.21)
project(caspian-sdk VERSION 1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
include(GNUInstallDirs)
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick Sql)
find_package(Qt6 6.4 QUIET COMPONENTS DBus Multimedia)

add_executable(caspian-run runner/main.cpp)
target_link_libraries(caspian-run PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Sql)
if(TARGET Qt6::DBus)
    target_link_libraries(caspian-run PRIVATE Qt6::DBus)
    target_compile_definitions(caspian-run PRIVATE CASPIAN_HAVE_DBUS=1)
endif()
if(TARGET Qt6::Multimedia)
    target_link_libraries(caspian-run PRIVATE Qt6::Multimedia)
    target_compile_definitions(caspian-run PRIVATE CASPIAN_HAVE_AUDIO=1)
endif()

set(SDK_SHARE ${CMAKE_INSTALL_DATADIR}/caspian/sdk)
install(TARGETS caspian-run RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(PROGRAMS cli/caspian DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES SDK-FA.md DESTINATION ${SDK_SHARE})
install(DIRECTORY qml python cpp examples DESTINATION ${SDK_SHARE}
        PATTERN "__pycache__" EXCLUDE)
