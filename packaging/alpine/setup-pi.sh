#!/bin/sh
# One-time setup on the Raspberry Pi: sh setup-pi.sh USERNAME caspian-shell-*.apk
set -eu
[ "$(id -u)" = 0 ] || { echo "run as root" >&2; exit 1; }
user=${1:?usage: setup-pi.sh USERNAME FILE.apk}
pkg=${2:?usage: setup-pi.sh USERNAME FILE.apk}
id "$user" >/dev/null

# Qt lives in the community repository
sed -i 's|^#\(.*/community\)$|\1|' /etc/apk/repositories
apk update
apk add --allow-untrusted "$pkg"

setup-devd udev
rc-update add dbus default
rc-service dbus start || true
for g in audio video input; do addgroup "$user" "$g" || true; done

# Raspberry Pi firmware: enable sound and the GPU driver
cfg=/boot/usercfg.txt
[ -f "$cfg" ] || cfg=/boot/config.txt
if [ -f "$cfg" ]; then
    mount -o remount,rw /boot 2>/dev/null || true
    for line in dtparam=audio=on dtoverlay=vc4-kms-v3d; do
        grep -qs "^$line" /boot/config.txt /boot/usercfg.txt || printf '\n%s\n' "$line" >>"$cfg"
    done
fi
echo "Done. Reboot, log in as $user on the console and run: caspian-start"
