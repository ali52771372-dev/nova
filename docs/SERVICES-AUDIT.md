# Service audit (Caspian on Alpine, Raspberry Pi 3)

Goal: find services and packages the phone/Pi build does not need, without
breaking boot, the shell, audio or Wi-Fi. Nothing is removed yet. Removal
needs measurements on the device first.

## Services enabled by the image

| Service | Enabled by | Status | Why |
|---|---|---|---|
| `dbus` | `pi3/inside.sh`, `setup-pi.sh` | keep | Needed by the shell, PipeWire and notifications |
| `udev` (eudev) | `pi3/inside.sh` | keep | Device nodes, USB mounts (automount rules) |
| `earlyoom` | `pi3/inside.sh` | keep | Memory guard; protects `caspian-shell` and `caspian-run` |
| `sysctl`, `modules`, `hostname`, `bootmisc`, `mount-ro`, `killprocs`, `savecache` | `alpine-base` defaults | keep | Standard boot sequence |
| `networking` / Wi-Fi helpers | not enabled by the image | check | Wi-Fi is handled by the shell's own services |
| `syslog` (busybox) | `alpine-base` default | check | Can be disabled if logs are not needed; `caspian-logs` reads the shell log, not syslog |

## Packages that may be removable (verify on the Pi)

| Package | Needed for | Check before removing |
|---|---|---|
| `xwayland`, `xkeyboard-config` | X11 apps | Required: the user ran X11 apps and saw the error when they were missing |
| `alsa-utils` | debugging sound | Probably removable; PipeWire does the work |
| `font-dejavu` | fallback font | Removable only if Caspian's own Selawik covers every glyph |
| `python3` | Python backends and the `caspian` CLI | Required |
| `qt6-qtquick3d` | 3D scenes | Optional; the shell can go without it |
| `pipewire-pulse` | apps that speak PulseAudio | Needed by `mpv` and many apps |

## How to measure (on the Pi)

```sh
rc-status -a                           # running services
ps -o pid,rss,comm | sort -k2 -n -r | head -20   # memory per process
apk info -s <package>                  # installed size
apk info -R <package>                  # who depends on it
```

Remove one item at a time, reboot, run `caspian doctor` and the shell tests,
then keep or revert. Record the RAM before and after with `free -m`.
