
# CASPIAN Shell - Caspian-style Wayland shell
# Compatible with Qt 6.4.2 / C++17 / Qt Quick / optional Kirigami

cmake_minimum_required(VERSION 3.21)

project(caspian-shell VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# Qt >= 6.4 (the old EXACT 6.4.2 requirement refused every other Qt 6 version)
find_package(Qt6 6.4 REQUIRED COMPONENTS
    Core
    Gui
    Quick
    QuickControls2
    Qml
)

qt_standard_project_setup()

# --------------------------------------------------
# libxcb — optional, only for the standalone X window manager (X11 app support)
# --------------------------------------------------
# Qt6 Wayland Compositor ships no ready-made XWayland QML type, so X11 apps are
# embedded by our own xcb-based XWM (src/core/Xwm.*). libxcb is the only extra
# dependency; if it is absent, Xwm compiles as a no-op stub (X11 stays off, the
# rest of the shell builds and runs unchanged).
find_path(XCB_INCLUDE_DIR xcb/xcb.h)
find_library(XCB_LIBRARY NAMES xcb)
if(XCB_INCLUDE_DIR AND XCB_LIBRARY)
    set(CASPIAN_HAVE_XCB TRUE)
    message(STATUS "libxcb found: X11 window manager enabled (X11 apps will be embedded)")
else()
    set(CASPIAN_HAVE_XCB FALSE)
    message(STATUS "libxcb NOT found: X11 window manager disabled (install libxcb-dev to enable)")
endif()

# --------------------------------------------------
# Options
# --------------------------------------------------

option(CASPIAN_WITH_KIRIGAMI "Use Kirigami for the theme layer" ON)
option(CASPIAN_BUILD_TESTS "Build unit tests" ON)

if(CASPIAN_BUILD_TESTS)
    enable_testing()
endif()

# --------------------------------------------------
# QML Sources
# --------------------------------------------------

set(CASPIAN_QML_FILES
    src/qml/Main.qml
    src/qml/Demo.qml
    src/qml/Shell.qml
    src/qml/TopBar.qml
    src/qml/NavBar.qml
    src/qml/StartMenu.qml
    src/qml/TileGrid.qml
    src/qml/FolderPopup.qml
    src/qml/Tile.qml
    src/qml/widgets/ClockWidget.qml
    src/qml/widgets/CalendarWidget.qml
    src/qml/widgets/QuickActionsWidget.qml
    src/qml/widgets/SystemWidget.qml
    src/qml/widgets/QuickNoteWidget.qml
    src/qml/widgets/StopwatchWidget.qml
    src/qml/AllAppsList.qml
    src/qml/ActionCenter.qml
    src/qml/AppIcon.qml
    src/qml/WallpaperPicker.qml
    src/qml/JumpList.qml
    src/qml/LockScreen.qml
    src/qml/SettingsPage.qml
    src/qml/ToggleSwitch.qml
    src/qml/Toast.qml
    src/qml/TaskView.qml
    src/qml/OnScreenKeyboard.qml
    src/qml/PinPad.qml
    src/qml/WifiPage.qml
    src/qml/DialerPage.qml
    src/qml/CallOverlay.qml
)

if(CASPIAN_WITH_KIRIGAMI)
    set(CASPIAN_THEME_FILE src/qml/Theme.qml)
else()
    set(CASPIAN_THEME_FILE src/qml-plain/Theme.qml)
endif()

list(APPEND CASPIAN_QML_FILES ${CASPIAN_THEME_FILE})

set_source_files_properties(${CASPIAN_THEME_FILE} PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)

# --------------------------------------------------
# Executable
# --------------------------------------------------

qt_add_executable(caspian-shell
    src/main.cpp

    src/core/DesktopEntry.h
    src/core/DesktopEntry.cpp

    src/core/AppRegistrar.h
    src/core/AppRegistrar.cpp

    src/core/TileModel.h
    src/core/TileModel.cpp

    src/core/AppListModel.h
    src/core/AppListModel.cpp

    src/core/AppLauncher.h
    src/core/AppUpdates.h
    src/core/AppLauncher.cpp
    src/core/AppUpdates.cpp

    src/core/AppLifecycle.h
    src/core/AppLifecycle.cpp

    # Qt-free, header-only core for the smart memory manager & app lifecycle.
    # Also unit-tested standalone (tests/standalone/test_lifecycle.cpp).
    src/core/lifecycle/LifecycleCore.h

    # Phase 5: compositor-managed Xwayland supervisor (X11 app support).
    src/core/XWaylandManager.h
    src/core/XWaylandManager.cpp

    # Standalone X window manager + embed item. The .cpp is guarded by
    # CASPIAN_HAVE_XCB; without libxcb it compiles as a no-op stub.
    src/core/Xwm.h
    src/core/Xwm.cpp
    src/core/XSurfaceItem.h
    src/core/XSurfaceItem.cpp

    src/core/ShellSettings.h
    src/core/ShellSettings.cpp

    src/core/IconProvider.h
    src/core/IconProvider.cpp

    src/core/ThumbStore.h
    src/core/ThumbStore.cpp

    src/core/SystemControl.h
    src/core/SystemControl.cpp

    src/core/NotificationServer.h
    src/core/NotificationServer.cpp

    src/core/LiveTileService.h
    src/core/LiveTileService.cpp

    src/core/InputInjector.h
    src/core/InputInjector.cpp

    src/core/IdleMonitor.h
    src/core/IdleMonitor.cpp

    src/core/NetworkService.h
    src/core/NetworkService.cpp

    src/core/TelephonyService.h
    src/core/TelephonyService.cpp
)

# --------------------------------------------------
# QML Module
# --------------------------------------------------

qt_add_qml_module(caspian-shell
    URI caspian.shell
    VERSION 1.0
    QML_FILES
        ${CASPIAN_QML_FILES}
    RESOURCES
        src/qml/icons/start-icon.png
        src/qml/icons/start-icon-dark.png
)

# Selawik (SIL OFL 1.1) — Segoe UI metric-compatible faces, bundled into the
# binary and registered in main.cpp as :/fonts/*.ttf. This is what gives the
# shell the Windows Phone type without depending on the device's fonts.
qt_add_resources(caspian-shell caspian_fonts
    PREFIX "/fonts"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/src/qml/fonts"
    FILES
        src/qml/fonts/Selawik-Light.ttf
        src/qml/fonts/Selawik-Regular.ttf
        src/qml/fonts/Selawik-Semibold.ttf
        src/qml/fonts/Selawik-Bold.ttf
        src/qml/fonts/Selawik-OFL.txt
)

# --------------------------------------------------
# Include Directories
# --------------------------------------------------

target_include_directories(caspian-shell PRIVATE
    src
    src/core
)

# --------------------------------------------------
# Qt Libraries
# --------------------------------------------------

target_link_libraries(caspian-shell PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Qml
)

# libxcb: optional — only the standalone X window manager needs it.
if(CASPIAN_HAVE_XCB)
    target_compile_definitions(caspian-shell PRIVATE CASPIAN_HAVE_XCB=1)
    target_include_directories(caspian-shell PRIVATE ${XCB_INCLUDE_DIR})
    target_link_libraries(caspian-shell PRIVATE ${XCB_LIBRARY})
endif()

# D-Bus is optional: when available, the shell can receive native desktop
# notifications through org.freedesktop.Notifications. Minimal builds remain
# possible without the QtDBus development package.
find_package(Qt6 6.4 QUIET COMPONENTS DBus)
if(TARGET Qt6::DBus)
    target_link_libraries(caspian-shell PRIVATE Qt6::DBus)
    target_compile_definitions(caspian-shell PRIVATE CASPIAN_HAVE_DBUS=1)
endif()

# --------------------------------------------------
# Native terminal application (PTY + libvterm)
# --------------------------------------------------

find_package(PkgConfig REQUIRED)
pkg_check_modules(VTERM REQUIRED IMPORTED_TARGET vterm)

qt_add_executable(caspian-terminal
    apps/terminal/main.cpp
    src/terminal/TerminalView.h
    src/terminal/TerminalView.cpp
)

set_source_files_properties(apps/terminal/Terminal.qml PROPERTIES QT_RESOURCE_ALIAS Terminal.qml)
qt_add_qml_module(caspian-terminal
    URI caspian.terminalapp
    VERSION 1.0
    RESOURCE_PREFIX "/terminal"
    NO_RESOURCE_TARGET_PATH
    QML_FILES apps/terminal/Terminal.qml
)

target_include_directories(caspian-terminal PRIVATE
    src/terminal
)

target_link_libraries(caspian-terminal PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Qml
    PkgConfig::VTERM
)

find_library(CASPIAN_UTIL_LIBRARY util)
if(CASPIAN_UTIL_LIBRARY)
    target_link_libraries(caspian-terminal PRIVATE ${CASPIAN_UTIL_LIBRARY})
endif()

# --------------------------------------------------
# caspiand: shared system-state daemon (Phase 2 shared services)
# A single session daemon owns /proc+/sys reads and exposes them over D-Bus at
# org.caspian.State, so the shell, TopBar and Monitor stop each re-reading /proc.
# Only built when Qt6::DBus is available (same condition as notifications).
if(TARGET Qt6::DBus)
    qt_add_executable(caspiand src/daemon/caspiand.cpp)
    target_include_directories(caspiand PRIVATE src src/core)
    target_link_libraries(caspiand PRIVATE Qt6::Core Qt6::DBus)
    install(TARGETS caspiand RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
    configure_file(
        data/dbus-1/services/org.caspian.State.service.in
        ${CMAKE_CURRENT_BINARY_DIR}/org.caspian.State.service
        @ONLY
    )
    configure_file(
        data/systemd/caspiand.service.in
        ${CMAKE_CURRENT_BINARY_DIR}/caspiand.service
        @ONLY
    )
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.caspian.State.service
        DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/caspiand.service
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/systemd/user)
endif()

# --------------------------------------------------
# Unit Tests
# --------------------------------------------------

if(CASPIAN_BUILD_TESTS)

    find_package(Qt6 6.4 REQUIRED COMPONENTS
        Test
        Qml
    )

    qt_add_executable(tst_tilemodel
        tests/tst_tilemodel.cpp
        src/core/TileModel.cpp
        src/core/DesktopEntry.cpp
    )

    target_include_directories(tst_tilemodel PRIVATE
        src
        src/core
    )

    target_link_libraries(tst_tilemodel PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Test
    )

    qt_add_executable(tst_iconprovider
        tests/tst_iconprovider.cpp
        src/core/IconProvider.cpp
    )
    target_include_directories(tst_iconprovider PRIVATE src src/core)
    target_link_libraries(tst_iconprovider PRIVATE
        Qt6::Core Qt6::Gui Qt6::Quick Qt6::Test)
    add_test(NAME tst_iconprovider COMMAND tst_iconprovider)
    set_tests_properties(tst_iconprovider PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    qt_add_executable(tst_livetileservice
        tests/tst_livetileservice.cpp
        src/core/LiveTileService.h
        src/core/LiveTileService.cpp
    )
    target_include_directories(tst_livetileservice PRIVATE src src/core)
    target_link_libraries(tst_livetileservice PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME tst_livetileservice COMMAND tst_livetileservice)

    qt_add_executable(tst_appupdates
        tests/tst_appupdates.cpp
        src/core/AppUpdates.h
        src/core/AppUpdates.cpp
    )
    target_include_directories(tst_appupdates PRIVATE src src/core)
    target_link_libraries(tst_appupdates PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME tst_appupdates COMMAND tst_appupdates)

    qt_add_executable(tst_memoryprofile tests/tst_memoryprofile.cpp)
    target_include_directories(tst_memoryprofile PRIVATE src src/core)
    target_link_libraries(tst_memoryprofile PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME tst_memoryprofile COMMAND tst_memoryprofile)

    qt_add_executable(tst_appregistrar
        tests/tst_appregistrar.cpp
        src/core/AppRegistrar.cpp
    )
    target_include_directories(tst_appregistrar PRIVATE src src/core)
    target_link_libraries(tst_appregistrar PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME tst_appregistrar COMMAND tst_appregistrar)

    qt_add_executable(tst_phoneservices
        tests/tst_phoneservices.cpp
        src/core/NetworkService.cpp
        src/core/TelephonyService.cpp
    )
    target_include_directories(tst_phoneservices PRIVATE src src/core)
    target_link_libraries(tst_phoneservices PRIVATE Qt6::Core Qt6::Qml Qt6::Test)
    add_test(NAME tst_phoneservices COMMAND tst_phoneservices)
    set_tests_properties(tst_phoneservices PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_test(
        NAME tst_tilemodel
        COMMAND tst_tilemodel
    )

    set_tests_properties(tst_tilemodel PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )

endif()

# --------------------------------------------------
# Installation
# --------------------------------------------------

include(GNUInstallDirs)

# --------------------------------------------------
# caspian-apps: notes, files, clock (small Qt Quick clients)
# QtMultimedia is optional on purpose: the media apps are complete either way.
# With it they play in-window; without it they browse the library and hand the
# file to mpv/ffplay/xdg-open, and MediaPlayerCore.qml is not shipped at all
# (so a device without the module cannot fail to import it).
find_package(Qt6 6.4 QUIET COMPONENTS Multimedia)
set(CASPIAN_APPS_QML
    apps/AppBase.qml
    apps/CapButton.qml
    apps/Notes.qml
    apps/Files.qml
    apps/Clock.qml
    apps/Messages.qml
    apps/Contacts.qml
    apps/Gallery.qml
    apps/Monitor.qml
    apps/Meter.qml
    apps/Music.qml
    apps/Video.qml
    apps/Calendar.qml
)
option(CASPIAN_REQUIRE_MULTIMEDIA "Fail the build if QtMultimedia is missing" OFF)
if(CASPIAN_REQUIRE_MULTIMEDIA AND NOT Qt6Multimedia_FOUND)
    message(FATAL_ERROR "QtMultimedia development package is missing (Alpine: qt6-qtmultimedia-dev)")
endif()
if(Qt6Multimedia_FOUND)
    message(STATUS "QtMultimedia found: Music and Video play in-window")
    list(APPEND CASPIAN_APPS_QML apps/MediaPlayerCore.qml)
endif()

qt_add_executable(caspian-apps apps/main.cpp)
qt_add_qml_module(caspian-apps
    URI caspian.apps
    VERSION 1.0
    RESOURCE_PREFIX "/"
    NO_RESOURCE_TARGET_PATH
    QML_FILES ${CASPIAN_APPS_QML}
)
if(Qt6Multimedia_FOUND)
    target_link_libraries(caspian-apps PRIVATE Qt6::Multimedia)
    target_compile_definitions(caspian-apps PRIVATE CASPIAN_WITH_MULTIMEDIA)
else()
    message(STATUS "QtMultimedia NOT found: Music and Video use an external player")
endif()
# The same Segoe faces for the built-in apps, so a calculator window does not
# fall back to DejaVu next to a Segoe shell.
qt_add_resources(caspian-apps caspian_apps_fonts
    PREFIX "/fonts"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/src/qml/fonts"
    FILES
        src/qml/fonts/Selawik-Light.ttf
        src/qml/fonts/Selawik-Regular.ttf
        src/qml/fonts/Selawik-Semibold.ttf
        src/qml/fonts/Selawik-Bold.ttf
)

set_target_properties(caspian-apps PROPERTIES AUTOMOC ON)
target_link_libraries(caspian-apps PRIVATE Qt6::Quick Qt6::Qml Qt6::Gui)

install(TARGETS caspian-shell caspian-apps caspian-terminal
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
# The same icons inside the binary, so tiles, the app list and the task
# switcher show the real glyph even before `cmake --install`. PNG is primary:
# a device image without the Qt SVG image plugin (very common on minimal
# builds) can still load it, and SVG is kept for crisp scaling where available.
set(CASPIAN_ICON_PNGS
    caspian-calendar caspian-clock caspian-contacts caspian-files caspian-gallery
    caspian-messages caspian-monitor caspian-music caspian-notes caspian-terminal caspian-video
    caspian-phone caspian-settings caspian-wifi
)
set(CASPIAN_ICON_FILES)
foreach(ico IN LISTS CASPIAN_ICON_PNGS)
    list(APPEND CASPIAN_ICON_FILES
        data/icons/png/${ico}.png
        data/icons/png/${ico}-mono.png
    )
endforeach()
qt_add_resources(caspian-shell caspian_bundled_icons
    PREFIX "/caspian-icons"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/data/icons/png"
    FILES ${CASPIAN_ICON_FILES}
)

install(
    DIRECTORY data/icons/hicolor/
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor
)
install(
    DIRECTORY data/icons/png/
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/192x192/apps
)

install(
    FILES
        data/applications/caspian-notes.desktop
        data/applications/caspian-files.desktop
        data/applications/caspian-clock.desktop
        data/applications/caspian-messages.desktop
        data/applications/caspian-contacts.desktop
        data/applications/caspian-gallery.desktop
        data/applications/caspian-monitor.desktop
        data/applications/caspian-music.desktop
        data/applications/caspian-video.desktop
        data/applications/caspian-calendar.desktop
        data/applications/caspian-terminal.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)

set(BINDIR ${CMAKE_INSTALL_FULL_BINDIR})
set(LIBEXECDIR ${CMAKE_INSTALL_FULL_LIBEXECDIR})

configure_file(
    data/systemd/caspian-shell.service.in
    ${CMAKE_CURRENT_BINARY_DIR}/caspian-shell.service
    @ONLY
)

configure_file(
    data/systemd/caspian-shell-session.sh.in
    ${CMAKE_CURRENT_BINARY_DIR}/caspian-shell-session.sh
    @ONLY
)

configure_file(
    data/caspian-start.in
    ${CMAKE_CURRENT_BINARY_DIR}/caspian-start
    @ONLY
)
install(
    PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/caspian-start
    DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(
    PROGRAMS data/caspian-audio-session
    DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}
)
install(
    PROGRAMS data/caspian-media-check data/caspian-audio-output data/caspian-mem
    DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# USB sticks mount by themselves (udev runs the helper as root) and the Files app
# can install .apk packages through a helper that only accepts files the user owns.
install(
    PROGRAMS data/usb/caspian-automount data/caspian-pkg-install
    DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}
)
install(
    PROGRAMS data/caspian-logs
    DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(
    FILES data/usb/90-caspian-usb.rules
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/udev/rules.d)

# Also in /etc, which udev reads on every build
install(
    FILES data/usb/90-caspian-usb.rules
    DESTINATION /etc/udev/rules.d
)

install(
    FILES ${CMAKE_CURRENT_BINARY_DIR}/caspian-shell.service
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/systemd/user
)

install(
    PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/caspian-shell-session.sh
    DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}
)

install(
    FILES data/wayland-sessions/caspian-shell.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/wayland-sessions
)


# --------------------------------------------------
# caspian-browser: GTK 4 + WebKitGTK 6 browser (apps/webkit-browser).
# Built only when both libraries are found; -DCASPIAN_WITH_BROWSER=OFF skips it.
# On Alpine it is the separate "caspian-shell-browser" subpackage (APKBUILD).
# --------------------------------------------------
option(CASPIAN_WITH_BROWSER "Build caspian-browser (GTK 4 + WebKitGTK 6)" ON)
enable_language(C)
if(CASPIAN_WITH_BROWSER)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(CASPIAN_GTK4 QUIET IMPORTED_TARGET gtk4)
        pkg_check_modules(CASPIAN_WEBKIT6 QUIET IMPORTED_TARGET webkitgtk-6.0)
    endif()
endif()
if(CASPIAN_WITH_BROWSER AND TARGET PkgConfig::CASPIAN_GTK4 AND TARGET PkgConfig::CASPIAN_WEBKIT6)
    message(STATUS "GTK4 + WebKitGTK 6 found: building caspian-browser")
    add_executable(caspian-browser apps/webkit-browser/caspian-browser.c)
    target_link_libraries(caspian-browser PRIVATE PkgConfig::CASPIAN_GTK4 PkgConfig::CASPIAN_WEBKIT6)
    install(TARGETS caspian-browser RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES data/applications/org.caspian.browser.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
elseif(CASPIAN_WITH_BROWSER)
    message(STATUS "GTK4 or WebKitGTK 6 missing: caspian-browser is not built")
endif()

# Caspian SDK: caspian-run, the `caspian` tool and the `import Caspian` library
add_subdirectory(sdk)

# caspian-compress: pushes a background app's memory into zram
add_executable(caspian-compress apps/compress/caspian-compress.c)
install(TARGETS caspian-compress RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

install(FILES data/caspian-mpv-input.conf DESTINATION ${CMAKE_INSTALL_DATADIR}/caspian
        RENAME mpv-input.conf)
