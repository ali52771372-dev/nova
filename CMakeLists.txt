
# NOVA Shell - Nova-style Wayland shell
# Compatible with Qt 6.4.2 / C++17 / Qt Quick / optional Kirigami

cmake_minimum_required(VERSION 3.21)

project(nova-shell VERSION 2.0.0 LANGUAGES CXX)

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
    set(NOVA_HAVE_XCB TRUE)
    message(STATUS "libxcb found: X11 window manager enabled (X11 apps will be embedded)")
else()
    set(NOVA_HAVE_XCB FALSE)
    message(STATUS "libxcb NOT found: X11 window manager disabled (install libxcb-dev to enable)")
endif()

# --------------------------------------------------
# Options
# --------------------------------------------------

option(NOVA_WITH_KIRIGAMI "Use Kirigami for the theme layer" ON)
option(NOVA_BUILD_TESTS "Build unit tests" ON)

if(NOVA_BUILD_TESTS)
    enable_testing()
endif()

# --------------------------------------------------
# QML Sources
# --------------------------------------------------

set(NOVA_QML_FILES
    src/qml/Main.qml
    src/qml/Demo.qml
    src/qml/Shell.qml
    src/qml/TopBar.qml
    src/qml/NavBar.qml
    src/qml/StartMenu.qml
    src/qml/TileGrid.qml
    src/qml/Tile.qml
    src/qml/WidgetPanel.qml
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

if(NOVA_WITH_KIRIGAMI)
    set(NOVA_THEME_FILE src/qml/Theme.qml)
else()
    set(NOVA_THEME_FILE src/qml-plain/Theme.qml)
endif()

list(APPEND NOVA_QML_FILES ${NOVA_THEME_FILE})

set_source_files_properties(${NOVA_THEME_FILE} PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)

# --------------------------------------------------
# Executable
# --------------------------------------------------

qt_add_executable(nova-shell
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
    src/core/AppLauncher.cpp

    src/core/AppLifecycle.h
    src/core/AppLifecycle.cpp

    # Qt-free, header-only core for the smart memory manager & app lifecycle.
    # Also unit-tested standalone (tests/standalone/test_lifecycle.cpp).
    src/core/lifecycle/LifecycleCore.h

    # Phase 5: compositor-managed Xwayland supervisor (X11 app support).
    src/core/XWaylandManager.h
    src/core/XWaylandManager.cpp

    # Standalone X window manager + embed item. The .cpp is guarded by
    # NOVA_HAVE_XCB; without libxcb it compiles as a no-op stub.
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

qt_add_qml_module(nova-shell
    URI nova.shell
    VERSION 1.0
    QML_FILES
        ${NOVA_QML_FILES}
    RESOURCES
        src/qml/icons/start-icon.png
        src/qml/icons/start-icon-dark.png
)

# Selawik (SIL OFL 1.1) — Segoe UI metric-compatible faces, bundled into the
# binary and registered in main.cpp as :/fonts/*.ttf. This is what gives the
# shell the Windows Phone type without depending on the device's fonts.
qt_add_resources(nova-shell nova_fonts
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

target_include_directories(nova-shell PRIVATE
    src
    src/core
)

# --------------------------------------------------
# Qt Libraries
# --------------------------------------------------

target_link_libraries(nova-shell PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Qml
)

# libxcb: optional — only the standalone X window manager needs it.
if(NOVA_HAVE_XCB)
    target_compile_definitions(nova-shell PRIVATE NOVA_HAVE_XCB=1)
    target_include_directories(nova-shell PRIVATE ${XCB_INCLUDE_DIR})
    target_link_libraries(nova-shell PRIVATE ${XCB_LIBRARY})
endif()

# D-Bus is optional: when available, the shell can receive native desktop
# notifications through org.freedesktop.Notifications. Minimal builds remain
# possible without the QtDBus development package.
find_package(Qt6 6.4 QUIET COMPONENTS DBus)
if(TARGET Qt6::DBus)
    target_link_libraries(nova-shell PRIVATE Qt6::DBus)
    target_compile_definitions(nova-shell PRIVATE NOVA_HAVE_DBUS=1)
endif()

# --------------------------------------------------
# Native terminal application (PTY + libvterm)
# --------------------------------------------------

find_package(PkgConfig REQUIRED)
pkg_check_modules(VTERM REQUIRED IMPORTED_TARGET vterm)

qt_add_executable(nova-terminal
    apps/terminal/main.cpp
    src/terminal/TerminalView.h
    src/terminal/TerminalView.cpp
)

qt_add_resources(nova-terminal nova_terminal_qml
    PREFIX "/terminal"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/apps/terminal"
    FILES
        apps/terminal/Terminal.qml
)

target_include_directories(nova-terminal PRIVATE
    src/terminal
)

target_link_libraries(nova-terminal PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Qml
    PkgConfig::VTERM
)

find_library(NOVA_UTIL_LIBRARY util)
if(NOVA_UTIL_LIBRARY)
    target_link_libraries(nova-terminal PRIVATE ${NOVA_UTIL_LIBRARY})
endif()

# --------------------------------------------------
# novad: shared system-state daemon (Phase 2 shared services)
# A single session daemon owns /proc+/sys reads and exposes them over D-Bus at
# org.nova.State, so the shell, TopBar and Monitor stop each re-reading /proc.
# Only built when Qt6::DBus is available (same condition as notifications).
if(TARGET Qt6::DBus)
    qt_add_executable(novad src/daemon/novad.cpp)
    target_include_directories(novad PRIVATE src src/core)
    target_link_libraries(novad PRIVATE Qt6::Core Qt6::DBus)
    install(TARGETS novad RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
    configure_file(
        data/dbus-1/services/org.nova.State.service.in
        ${CMAKE_CURRENT_BINARY_DIR}/org.nova.State.service
        @ONLY
    )
    configure_file(
        data/systemd/novad.service.in
        ${CMAKE_CURRENT_BINARY_DIR}/novad.service
        @ONLY
    )
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.nova.State.service
        DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/novad.service
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/systemd/user)
endif()

# --------------------------------------------------
# Unit Tests
# --------------------------------------------------

if(NOVA_BUILD_TESTS)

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
# nova-apps: calculator, notes, files, clock (small Qt Quick clients)
# QtMultimedia is optional on purpose: the media apps are complete either way.
# With it they play in-window; without it they browse the library and hand the
# file to mpv/ffplay/xdg-open, and MediaPlayerCore.qml is not shipped at all
# (so a device without the module cannot fail to import it).
find_package(Qt6 6.4 QUIET COMPONENTS Multimedia)
set(NOVA_APPS_QML
    apps/AppBase.qml
    apps/CapButton.qml
    apps/Calculator.qml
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
option(NOVA_REQUIRE_MULTIMEDIA "Fail the build if QtMultimedia is missing" OFF)
if(NOVA_REQUIRE_MULTIMEDIA AND NOT Qt6Multimedia_FOUND)
    message(FATAL_ERROR "QtMultimedia development package is missing (Alpine: qt6-qtmultimedia-dev)")
endif()
if(Qt6Multimedia_FOUND)
    message(STATUS "QtMultimedia found: Music and Video play in-window")
    list(APPEND NOVA_APPS_QML apps/MediaPlayerCore.qml)
endif()

qt_add_executable(nova-apps apps/main.cpp)
qt_add_resources(nova-apps nova_apps_qml
    PREFIX "/apps"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/apps"
    FILES ${NOVA_APPS_QML}
)
if(Qt6Multimedia_FOUND)
    target_link_libraries(nova-apps PRIVATE Qt6::Multimedia)
    target_compile_definitions(nova-apps PRIVATE NOVA_WITH_MULTIMEDIA)
else()
    message(STATUS "QtMultimedia NOT found: Music and Video use an external player")
endif()
# The same Segoe faces for the built-in apps, so a calculator window does not
# fall back to DejaVu next to a Segoe shell.
qt_add_resources(nova-apps nova_apps_fonts
    PREFIX "/fonts"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/src/qml/fonts"
    FILES
        src/qml/fonts/Selawik-Light.ttf
        src/qml/fonts/Selawik-Regular.ttf
        src/qml/fonts/Selawik-Semibold.ttf
        src/qml/fonts/Selawik-Bold.ttf
)

set_target_properties(nova-apps PROPERTIES AUTOMOC ON)
target_link_libraries(nova-apps PRIVATE Qt6::Quick Qt6::Qml Qt6::Gui)

install(TARGETS nova-shell nova-apps nova-terminal
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
# The same icons inside the binary, so tiles, the app list and the task
# switcher show the real glyph even before `cmake --install`. PNG is primary:
# a device image without the Qt SVG image plugin (very common on minimal
# builds) can still load it, and SVG is kept for crisp scaling where available.
set(NOVA_ICON_PNGS
    nova-calculator nova-calendar nova-clock nova-contacts nova-files nova-gallery
    nova-messages nova-monitor nova-music nova-notes nova-terminal nova-video
    nova-phone nova-settings nova-wifi
)
set(NOVA_ICON_FILES)
foreach(ico IN LISTS NOVA_ICON_PNGS)
    list(APPEND NOVA_ICON_FILES
        data/icons/png/${ico}.png
        data/icons/png/${ico}-mono.png
    )
endforeach()
qt_add_resources(nova-shell nova_bundled_icons
    PREFIX "/nova-icons"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/data/icons/png"
    FILES ${NOVA_ICON_FILES}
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
        data/applications/nova-calculator.desktop
        data/applications/nova-notes.desktop
        data/applications/nova-files.desktop
        data/applications/nova-clock.desktop
        data/applications/nova-messages.desktop
        data/applications/nova-contacts.desktop
        data/applications/nova-gallery.desktop
        data/applications/nova-monitor.desktop
        data/applications/nova-music.desktop
        data/applications/nova-video.desktop
        data/applications/nova-calendar.desktop
        data/applications/nova-terminal.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)

set(BINDIR ${CMAKE_INSTALL_FULL_BINDIR})
set(LIBEXECDIR ${CMAKE_INSTALL_FULL_LIBEXECDIR})

configure_file(
    data/systemd/nova-shell.service.in
    ${CMAKE_CURRENT_BINARY_DIR}/nova-shell.service
    @ONLY
)

configure_file(
    data/systemd/nova-shell-session.sh.in
    ${CMAKE_CURRENT_BINARY_DIR}/nova-shell-session.sh
    @ONLY
)

configure_file(
    data/nova-start.in
    ${CMAKE_CURRENT_BINARY_DIR}/nova-start
    @ONLY
)
install(
    PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/nova-start
    DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(
    PROGRAMS data/nova-audio-session
    DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}
)
install(
    PROGRAMS data/nova-media-check data/nova-audio-output
    DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(
    FILES ${CMAKE_CURRENT_BINARY_DIR}/nova-shell.service
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/systemd/user
)

install(
    PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/nova-shell-session.sh
    DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}
)

install(
    FILES data/wayland-sessions/nova-shell.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/wayland-sessions
)


# --------------------------------------------------
# nova-browser: GTK 4 + WebKitGTK 6 browser (apps/webkit-browser).
# Built only when both libraries are found; -DNOVA_WITH_BROWSER=OFF skips it.
# On Alpine it is the separate "nova-shell-browser" subpackage (APKBUILD).
# --------------------------------------------------
option(NOVA_WITH_BROWSER "Build nova-browser (GTK 4 + WebKitGTK 6)" ON)
enable_language(C)
if(NOVA_WITH_BROWSER)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(NOVA_GTK4 QUIET IMPORTED_TARGET gtk4)
        pkg_check_modules(NOVA_WEBKIT6 QUIET IMPORTED_TARGET webkitgtk-6.0)
    endif()
endif()
if(NOVA_WITH_BROWSER AND TARGET PkgConfig::NOVA_GTK4 AND TARGET PkgConfig::NOVA_WEBKIT6)
    message(STATUS "GTK4 + WebKitGTK 6 found: building nova-browser")
    add_executable(nova-browser apps/webkit-browser/nova-browser.c)
    target_link_libraries(nova-browser PRIVATE PkgConfig::NOVA_GTK4 PkgConfig::NOVA_WEBKIT6)
    install(TARGETS nova-browser RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES data/applications/org.nova.browser.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
elseif(NOVA_WITH_BROWSER)
    message(STATUS "GTK4 or WebKitGTK 6 missing: nova-browser is not built")
endif()
