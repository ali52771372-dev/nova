# caspian-shell

**Current source version: 2.0.0**

Caspian 2.0: one launcher per app with a live system theme, real bundled icons,
new Music / Video / Calendar apps, reworked calculator, notes, files, clock,
messages, contacts, gallery and monitor, and a 2 GB memory profile.
See [CASPIAN-2.0-FA.md](CASPIAN-2.0-FA.md) (Persian) for the full change list.

## Customising the Start icon

The Start button icon lives in one place: `src/qml/NavBar.qml` (section
"START BUTTON ICON"). To use your own icon without rebuilding, put
`start-icon.svg` (or `start-icon.png`) next to `settings.json`, normally
`~/.config/caspian-shell/`, and restart the shell. A template is in
`assets/start-icon.svg`. Without a file, the bundled icon `src/qml/icons/start-icon.png` (white, dark theme) and `start-icon-dark.png` (light theme) is used.

## Latest changes

## v1.0.1 - build fixes (compiled and tested)

- Bundled fonts are located in the resource tree instead of being hardcoded
  (`qt_add_resources` keeps the relative path, so `:/fonts/x.ttf` did not exist);
  `BASE` added in CMake for `caspian-shell` and `caspian-apps`.
- The QML entry point is looked up the same way (`shellQmlUrl`), because the
  real build's prefix is `qrc:/caspian/shell/...`, not `qrc:/qt/qml/caspian/shell/...`.
- Verified here with Qt 6.4.2: `cmake` + build of all three binaries, `ctest`
  4/4 passing, `caspian-shell --demo` rendering with four Selawik faces and no
  QML warnings.
- Runtime QML modules the device needs: `qml6-module-qtqml-workerscript`,
  `qml6-module-qtquick-controls`, `-layouts`, `-templates`, `-window`.


## v1.0 - Windows Phone feel, and a real 2 GB profile

- **Segoe type, bundled.** Selawik (SIL OFL 1.1, Segoe UI metric-compatible)
  ships in `src/qml/fonts/`, is compiled into the binary as `:/fonts/*` and
  registered in `main.cpp`, so headings, tiles, the lock clock and the app
  list keep Segoe proportions on any board. Missing glyphs (Persian, CJK) fall
  back per character to the system font.
- **Lock screen composition** follows the phone: clock in the upper third,
  date under it, the block lifts and fades while you drag, and a slow chevron
  bob marks the way in (off on low RAM).
- **App list**: big accent section letters with hairline rules, taller rows,
  and the grey magnifier search field of the platform instead of an HTML-ish
  white box.
- **Action Center**: the floating "Expand" pill is now a round corner chevron
  that rotates with the state.
- **2 GB profile** (`Theme.lowRam`, published from `/proc/meminfo` by
  `main.cpp`): animation durations default to 0.75, the wallpaper parallax and
  the per-tile entrance stagger are switched off, and the live-tile flip runs
  on a 15 s cadence instead of 8.5 s. Above 2.5 GB nothing is dropped.
- **Fixes**: the shell loaded its QML from `qrc:/caspian/shell/...`, which is not
  where `qt_add_qml_module` puts it (`qrc:/qt/qml/caspian/shell/...`) — a release
  build would have started to a blank screen; the About page printed the distro
  version twice; `tools/qml-preview` now loads the bundled fonts and no longer
  warns about stub gaps.


- Tile resize: in edit mode every tile has an arrow on its left edge; each tap
  steps Small -> Medium -> Wide and back. The arrow points right when the next
  tap enlarges the tile and left when it shrinks it.
- Action Center redesigned with a frosted-glass look (translucent layers, soft
  highlights, rounded cards, new sliders and notification cards).
- The project was renamed to **caspian** (binaries `caspian-shell`, `caspiand`,
  `caspian-start`, env vars `CASPIAN_*`, config folder `caspian-shell`).


> Target compatibility: **Qt 6.4 or newer** (C++17; developed against 6.4.2). The desktop build uses the plain Qt Quick Controls theme; device mode additionally requires the QtWayland Compositor QML module and, when enabled, KDE Kirigami compatible with the installed Qt version.

A tile-based mobile shell for Linux phones and small boards:
Qt 6.4.2 / Qt Quick / QML on a **QtWayland.Compositor** compositor core, with
Kirigami as the adaptive UI base. Designed for a **512 MB RAM** device.

## v0.9 - Desktop / tablet split layout, widgets, responsive apps

- **Split Start screen** on desktop and tablet-sized screens (>= about 42 x 28 grid units, DPI aware):
  live tiles in the left half, a **widget panel** in the right half. Phones keep the classic
  single tile column. Settings > Start > *Start layout* can force `Auto`, `Phone` or `Desktop / tablet`.
- **Widgets** (`src/qml/WidgetPanel.qml`): clock + date, CPU / RAM / storage / battery meters,
  month calendar, quick actions, calculator, quick note (saved to `~/.local/share/caspian/quicknote.txt`)
  and stopwatch. The panel is only built while the wide layout is active. Data comes from the
  extended `LiveTileService` (`cpuPercent`, `memPercent`, `diskPercent`, `uptimeText`, ...).
- Settings, Wi-Fi, Dialer and the Action Center open as a right-hand flyout on wide screens.
- **Responsive system apps**: `AppBase` now derives its unit from `min(width / 20, height / 32)`,
  centres content in a frame with a per-app `maxContent`, and exposes `contentWidth`,
  `wideWindow` and `landscape`. Gallery adds columns on wide windows, Monitor splits into
  meters + process list, every app has a minimum window size.
- `tools/qml-preview` has a `LiveTiles` stub, so `--size 1280x800` previews the split layout.

## v0.8 - Phone essentials: keyboard, PIN, Wi-Fi, calls, power

- **On-screen keyboard** (English, Persian, symbols) that types into shell fields *and* Wayland
  clients (scancode injection + seat keymap switch). Appears for shell text fields; for apps use
  the keyboard button at the right of the navigation bar. Apps are resized, not covered.
- **PIN lock** (4-8 digits, salted + iterated SHA-256, throttled after 5 wrong tries).
- **Screen off + auto-lock** (idle monitor, black cover, backlight via `brightnessctl -s/-r`).
- **Wi-Fi picker** inside the shell (scan, join with password, forget) using `nmcli`.
- **Telephony** through ModemManager (`mmcli`): operator + signal in the status bar, dialer,
  incoming-call screen above the lock screen, ringtone, optional `callaudiocli` routing.
- **Quick settings**: Quiet hours, Flashlight, Screenshot, Phone, in-app Networks.
- Built-in Start entries (Phone, Settings, Wi-Fi) and pop-up banners for D-Bus notifications
  (suppressed by Quiet hours).
- System apps in `caspian-apps`: Messages (SMS), Contacts, Gallery, System Monitor, plus Calculator, Notes, Files, Clock.
- `tools/selftest.sh` collects every warning in one log.
- New unit tests: `tst_phoneservices` (nmcli / ModemManager parsers).

Persian guide with setup, permissions and known limits: `UPGRADE-0.8-FA.md`.

## v0.6 - Application launch reliability and Start-key safety

- `Terminal=true` desktop applications are launched inside an installed terminal emulator (Micro and similar CLI tools no longer start as invisible background processes).
- `TryExec` is checked before launch and missing executables are reported instead of silently failing.
- The launcher no longer forces Qt, GTK and Firefox onto a single Wayland backend. It passes the shell Wayland socket while preserving an existing X11 `DISPLAY` for an XWayland bridge.
- Launch attempts and failures are recorded in `~/.local/state/caspian-shell/launcher.log`.
- Version 0.7 passes the Wayland session environment to each detached child process; see `CHANGES.md` for the environment policy and current XWayland limitation.
- Start is now a Home action: pressing it while already on Start returns to the main tile page instead of hiding the whole Start surface and exposing a black background.
- Super/Meta key handling is added when the shell has keyboard focus. A compositor-level global shortcut is still required to intercept the key while a client application owns keyboard focus.

**X11 compatibility note:** CASPIAN ships a standalone X window manager for rootless Xwayland. In compositor mode it spawns `Xwayland -rootless -terminate -displayfd` (auto-enabled when the `Xwayland` binary is present; `CASPIAN_XWAYLAND=0` forces it off), publishes the chosen `DISPLAY=:N` to launched clients, and runs a libxcb-based XWM that becomes the WM on the Xwayland root, tracks top-level windows (title, `WM_CLASS`, `_NET_WM_PID`, `_NET_WM_ICON`), pulls their pixels with `xcb_get_image` into an `XSurfaceItem` inside appArea, and forwards pointer/keyboard input. X11 apps therefore appear in the task switcher and are registered with the RAM manager exactly like Wayland apps. Qt6 Wayland Compositor exposes no ready-made XWayland QML type, so this standalone XWM (the only extra dependency is `libxcb`) is the supported path; if `libxcb`-dev is absent at build time, the XWM compiles as a no-op stub (X11 stays off, the rest of the shell is unaffected). Tested X11 apps: `xterm`, `xclock`, `xcalc`, Mousepad and other GTK/Qt X11 apps.

## v0.5 - Live system tiles and running-app switcher improvements

- Action Center Wi-Fi and Bluetooth switches call NetworkManager (`nmcli`) and BlueZ (`bluetoothctl`) and refresh their real state.
- Airplane mode disables NetworkManager radios and Bluetooth together; volume supports PipeWire (`wpctl`) or PulseAudio (`pactl`); brightness supports `brightnessctl`.
- Action Center sliders and shortcuts open the host's network, sound, Bluetooth and display settings tools.
- Settings now includes system shortcuts and confirmation-protected lock, suspend, restart and shutdown actions.
- Tapping the status bar opens Action Center; notification cards can be dismissed individually or cleared together.
- When QtDBus is available and no other notification daemon owns the service, standalone mode exports `org.freedesktop.Notifications` so Linux apps can send notifications to the shell.
- Unsupported controls report that the required backend is missing instead of silently pretending to change system state.
- C++ LiveTileService supplies live clock/calendar, battery, network and memory information from Linux sysfs/procfs.
- Task switcher shows app identifiers and supports closing all tasks even when only one app is open.

## v0.3 - Task switcher: long-press Back shows running apps (switch / close / close all)

## v0.2 - Caspian look

Flat black/white theme with the 20 classic accent colours, clean light type,
tile press-tilt and turnstile/entrance animations, Caspian status bar (battery, Wi-Fi),
thin-glyph navigation bar, Start without search box,
letter **jump list**, finger-tracking **action center** with quick actions and
notifications, **lock screen** (swipe up), **Settings > personalization**
(dark/light + accent). `--no-lock` skips the lock screen. See `CHANGES.md` and
`INSTALL-FA.md` (Persian install guide).

Preview the QML in seconds without building C++: `pip install PySide6-Essentials`
then `python3 tools/qml-preview/preview.py` (see that script's docstring).

## Features (skeleton scope)

- Wayland compositor built with `QtWayland.Compositor` (xdg-shell, popups,
  touch + pointer input, keyboard focus via `takeFocus()`)
- CASPIAN Start screen: live-tile grid (Small/Medium/Wide), drag-to-reorder,
  automatic reflow portrait/landscape, alphabetical all-apps list with
  letter sections, search bar, bottom nav bar (Back/Start/Search)
- Action Center quick-settings panel (top edge swipe or status-bar tap)
- `.desktop` application scanner and launcher (XDG data dirs, field codes)
- JSON persistence (tile layout + theme/accent), atomic writes
- `--demo` mode: the same UI in a plain window for desktop dev/CI
- systemd user session unit + wayland-sessions .desktop entry

## Build

Install Qt **6.4.2** with the Qt Quick, Qt Quick Controls 2, Qt QML and (for device mode) Qt Wayland Compositor components. QtDBus is optional but recommended for native notifications. For the desktop fallback build, Kirigami is not required.

```sh
./build.sh desktop        # no Kirigami needed; runs with --demo
./build.sh device         # native on the device (uses Kirigami)
./build.sh cross          # cross build (see cmake/toolchain-aarch64.cmake)
```

## Run

```sh
# Desktop / CI - plain window, no compositor:
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
    build-desktop/caspian-shell --demo

# Device - becomes the Wayland display server:
build-device/caspian-shell
```

### Optional Linux integrations

- Wi-Fi / airplane mode: NetworkManager and `nmcli`
- Bluetooth: BlueZ and `bluetoothctl`
- Volume: `wpctl` (PipeWire) or `pactl` (PulseAudio)
- Brightness: `brightnessctl` plus permission to control the device
- Settings shortcuts: an installed host settings application (for example `pavucontrol`, `nm-connection-editor`, `blueman-manager` or Xfce/GNOME/KDE settings)
- Native notifications: QtDBus development component and an available session bus. In a normal desktop session another notification daemon may already own the standard service name; the shell will not replace it.

## Unit tests

```sh
ctest --test-dir build-desktop
```

## Layout of this tree

```
CMakeLists.txt              one QML module (caspian.shell): C++ types + QML
src/main.cpp                entry point (--demo, style selection)
src/core/DesktopEntry.*     .desktop parser (Desktop Entry spec subset)
src/core/TileModel.*        tile model + first-fit packer + JSON persistence
src/core/InputInjector.*    OSK key delivery
src/core/IdleMonitor.*      screen-off / auto-lock timer
src/core/NetworkService.*   nmcli Wi-Fi picker backend
src/core/TelephonyService.* ModemManager calls + signal
src/core/LiveTileService.*  real clock/calendar/battery/network/memory tile data
src/core/AppListModel.*     alphabetical all-apps model with sections
src/core/AppLauncher.*      XDG scan + QProcess launch + session env
src/core/ShellSettings.*    theme/accent settings, debounced atomic save
src/qml/Main.qml            compositor root (device mode)
src/qml/Demo.qml            plain-window root (demo mode)
src/qml/Shell.qml           shell surface: start menu + bars + action center
src/qml-plain/Theme.qml     fallback theme (used when Kirigami is off)
data/systemd/…              user session unit + wrapper script
data/wayland-sessions/…     display-manager session entry
tests/tst_tilemodel.cpp     QtTest suite for the tile packer
tests/tst_livetileservice.cpp QtTest suite for live tile data categories
```


راهنمای فارسی نسخه ۰.۷: `UPGRADE-0.7-FA.md`

## Native CASPIAN Terminal

The shell includes a native terminal window backed by a real Linux PTY and
libvterm. It launches the user's login shell (`$SHELL`, falling back to Bash),
supports interactive terminal applications, ANSI colours, keyboard navigation,
paste, and automatic PTY resizing.

On Debian/Ubuntu, install the terminal development dependency once:

```sh
./tools/install-terminal-deps.sh
```

Then build normally:

```sh
./build.sh desktop
```

The `Terminal` application is registered in the CASPIAN app list. The terminal
uses `libvterm-dev` at build time; it does not bundle or replace the system shell.

## Changes for small devices (Raspberry Pi, 512 MB - 1 GB, Qt 6.5+)

- **QML module lookup on Qt >= 6.5:** `main.cpp` adds `qrc:/` to the engine's import path. Newer Qt no longer searches it, so without this `Theme` and `Shell` do not resolve.
- **Icons on a minimal image:** `IconProvider::findIconFile` falls back to a search over all icon contexts and both directory layouts (hicolor/Papirus and Breeze).
- **App lifecycle (Caspian model):** `Main.qml` freezes (SIGSTOP) apps that have been in the background for 4 s and ends the least recently used one when there are too many (3 below 768 MB RAM, else 6) or free memory drops below 12 %. Apps listed in `$CASPIAN_NOFREEZE` (comma separated app ids) are never frozen. The process-tree helpers live in `AppLauncher` (`freezeProcess`, `killProcess`, `availableMemoryKb`, ...).
