#!/bin/sh
# Runs as root inside Alpine aarch64. Builds the apk, the rootfs and the image.
set -eu
src=$(cd "$(dirname "$0")/.." && pwd)
out=$src/out
mkdir -p "$out"
exec 3>&1
log() { echo ">>> [$(date +%H:%M:%S)] $*" >&3; }
die() { echo "XXX $*" >&2; exit 1; }
[ "$(id -u)" = 0 ] || die "run as root"
rel=v$(cut -d. -f1,2 /etc/alpine-release)

# ---- mirrors: switch to the next one whenever a download step fails
MIRRORS="${CASPIAN_MIRROR:-} https://dl-cdn.alpinelinux.org/alpine https://mirrors.edge.kernel.org/alpine https://mirror.arvancloud.ir/alpine https://ftp.ir.freebsd.org/alpine"
use_mirror() {
    printf '%s/%s/main\n%s/%s/community\n' "$1" "$rel" "$1" "$rel" >/etc/apk/repositories
    [ -z "${R:-}" ] || cp /etc/apk/repositories "$R/etc/apk/repositories"
}
pick_mirror() {
    for m in $MIRRORS; do
        use_mirror "$m"
        if apk update >/dev/null 2>&1; then log "mirror: $m"; return 0; fi
        log "mirror failed: $m"
    done
    return 1
}
retry() {
    n=1
    until "$@"; do
        [ "$n" -lt 4 ] || return 1
        log "failed (try $n): $* -> repairing and retrying"
        sleep $((n * 5))
        pick_mirror || true
        apk fix >/dev/null 2>&1 || true
        [ -z "${R:-}" ] || apk --root "$R" fix >/dev/null 2>&1 || true
        n=$((n + 1))
    done
}

R=""
pick_mirror || die "no Alpine mirror reachable (set CASPIAN_MIRROR)"
retry apk add --no-cache alpine-sdk e2fsprogs dosfstools mtools sfdisk || die "cannot install build tools"

# ---- 1) build the CASPIAN package (skipped if an earlier run already made it)
apkfile() { ls "$src"/packaging/alpine/out/caspian-shell-[0-9]*.apk 2>/dev/null | head -n1; }
if [ -z "$(apkfile)" ]; then
    log "building CASPIAN"
    if ! sh "$src/packaging/alpine/build-apk.sh"; then
        log "build failed -> retrying with one job (low memory)"
        pick_mirror || true
        if ! CMAKE_BUILD_PARALLEL_LEVEL=1 sh "$src/packaging/alpine/build-apk.sh"; then
            log "still failing -> retrying without in-window audio/video"
            sed -i -e 's/CASPIAN_REQUIRE_MULTIMEDIA=ON/CASPIAN_REQUIRE_MULTIMEDIA=OFF/' \
                   -e 's/qt6-qtmultimedia-ffmpeg//' -e 's/qt6-qtmultimedia-dev//' \
                   -e 's/qt6-qtmultimedia//' "$src/packaging/alpine/APKBUILD"
            CMAKE_BUILD_PARALLEL_LEVEL=1 sh "$src/packaging/alpine/build-apk.sh" ||
                die "CASPIAN does not compile; send the error lines above"
        fi
    fi
fi
[ -n "$(apkfile)" ] || die "no apk produced"

# ---- 2) root filesystem
log "creating the Raspberry Pi system"
R=$(mktemp -d /tmp/rootfs.XXXXXX)
chmod 755 "$R"
mkdir -p "$R/etc/apk/keys" "$R/etc/mkinitfs" "$R/dev" "$R/boot"
cp /usr/share/apk/keys/*.pub /etc/apk/keys/*.pub "$R/etc/apk/keys/" 2>/dev/null || true
cp /etc/apk/repositories "$R/etc/apk/repositories"
echo 'features="base ext4 kms mmc scsi usb"' >"$R/etc/mkinitfs/mkinitfs.conf"
mknod -m 666 "$R/dev/null" c 1 3 2>/dev/null || true
mknod -m 666 "$R/dev/zero" c 1 5 2>/dev/null || true
mknod -m 666 "$R/dev/urandom" c 1 9 2>/dev/null || true
add() { apk --root "$R" add "$@"; }

retry apk add --root "$R" --initdb --update-cache alpine-base linux-rpi raspberrypi-bootloader mkinitfs eudev \
    udev-init-scripts udev-init-scripts-openrc dbus e2fsprogs || die "base system failed"
retry add --allow-untrusted "$(apkfile)" || die "installing CASPIAN failed"
# memory guard: when RAM runs out, end the biggest background app before the
# whole system freezes. Optional: a missing package only logs a note.
if retry apk add --root "$R" earlyoom; then
    mkdir -p "$R/etc/conf.d"
    cat >"$R/etc/conf.d/earlyoom" <<'C'
# start killing at 5% free RAM and 10% free swap; never kill the shell
EARLYOOM_ARGS="-m 5 -s 10 --avoid '(^|/)(caspian-shell|caspian-run|init|sshd)$'"
C
    chroot "$R" rc-update add earlyoom default >/dev/null 2>&1 || log "earlyoom: could not enable"
else
    log "earlyoom not installed; the memory guard is off"
fi
# kernel memory settings for a small device
mkdir -p "$R/etc/sysctl.d"
cat >"$R/etc/sysctl.d/50-caspian-memory.conf" <<'C'
vm.swappiness = 100
vm.vfs_cache_pressure = 50
vm.min_free_kbytes = 16384
C
# the browser is a separate package built from the same sources
browser=$(ls "$src"/packaging/alpine/out/caspian-shell-browser-*.apk 2>/dev/null | head -n1)
if [ -n "$browser" ]; then
    retry add --allow-untrusted "$(apkfile)" "$browser" || die "installing the browser failed"
else
    die "browser package was not built"
fi

# Extras: one by one, so a single missing package never stops the build
: >"$out/skipped-packages.txt"
for p in linux-firmware-brcm wireless-regdb networkmanager networkmanager-cli \
    networkmanager-wifi wpa_supplicant polkit bluez brightnessctl pulseaudio-utils \
    chrony openssh doas ca-certificates rtkit cloud-utils-growpart e2fsprogs-extra sfdisk tzdata bubblewrap \
    xwayland xkeyboard-config qt6-qtwayland qt6-qtquick3d; do
    add "$p" || retry add "$p" || { echo "$p" >>"$out/skipped-packages.txt"; log "skipped: $p"; }
done

# ---- 3) configuration
log "configuring"
printf '/dev/mmcblk0p2 / ext4 rw,noatime 0 1\n/dev/mmcblk0p1 /boot vfat rw,noatime 0 2\n' >"$R/etc/fstab"
echo caspian-pi >"$R/etc/hostname"
printf '127.0.0.1 localhost caspian-pi\n' >"$R/etc/hosts"
printf 'auto lo\niface lo inet loopback\n' >"$R/etc/network/interfaces"

svc() { [ ! -e "$R/etc/init.d/$2" ] || ln -sf "/etc/init.d/$2" "$R/etc/runlevels/$1/$2"; }
for s in devfs dmesg udev udev-trigger udev-settle; do svc sysinit $s; done
for s in modules swclock sysctl hostname bootmisc syslog; do svc boot $s; done
for s in dbus networkmanager bluetooth chronyd local; do svc default $s; done
[ "${CASPIAN_SSH:-0}" != 1 ] || svc default sshd
for s in mount-ro killprocs savecache; do svc shutdown $s; done

pass=${CASPIAN_PASSWORD:-caspian}
chroot "$R" adduser -D -s /bin/ash caspian
printf 'caspian:%s\n' "$pass" | chroot "$R" chpasswd
chroot "$R" passwd -l root >/dev/null
for g in audio video input render netdev plugdev wheel; do
    chroot "$R" addgroup caspian "$g" 2>/dev/null || true
done

# Reboot/Shut down buttons: CASPIAN calls loginctl, which Alpine does not have
mkdir -p "$R/etc/doas.d" "$R/usr/local/bin" "$R/etc/polkit-1/rules.d" \
    "$R/etc/local.d" "$R/etc/NetworkManager/system-connections"
cat >"$R/etc/doas.d/caspian.conf" <<'C'
permit persist :wheel
permit nopass caspian cmd /sbin/reboot
permit nopass caspian cmd /sbin/poweroff
permit nopass caspian cmd /usr/bin/caspian-compress
permit nopass caspian cmd /usr/libexec/caspian-pkg-install
C
chmod 600 "$R/etc/doas.d/caspian.conf"
cat >"$R/usr/local/bin/loginctl" <<'C'
#!/bin/sh
case "${1:-}" in
  reboot) exec doas /sbin/reboot ;;
  poweroff) exec doas /sbin/poweroff ;;
esac
exit 1
C
chmod 755 "$R/usr/local/bin/loginctl"
cat >"$R/etc/polkit-1/rules.d/50-caspian.rules" <<'C'
polkit.addRule(function(action, subject) {
  if (action.id.indexOf("org.freedesktop.NetworkManager.") == 0 && subject.isInGroup("netdev"))
    return polkit.Result.YES;
});
C
if [ -n "${CASPIAN_WIFI_SSID:-}" ]; then
    f=$R/etc/NetworkManager/system-connections/wifi.nmconnection
    printf '[connection]\nid=wifi\ntype=wifi\n[wifi]\nssid=%s\n[wifi-security]\nkey-mgmt=wpa-psk\npsk=%s\n' \
        "$CASPIAN_WIFI_SSID" "${CASPIAN_WIFI_PSK:-}" >"$f"
    chmod 600 "$f"
fi

# first boot: grow the root partition to fill the SD card
cat >"$R/etc/local.d/10-expand.start" <<'C'
#!/bin/sh
[ -f /etc/caspian-expanded ] && exit 0
growpart /dev/mmcblk0 2; partx -u /dev/mmcblk0 2>/dev/null
resize2fs /dev/mmcblk0p2 && touch /etc/caspian-expanded
C
# compressed swap in RAM (Pi 3 has only 1 GB)
cat >"$R/etc/local.d/20-zram.start" <<'C'
#!/bin/sh
modprobe zram || exit 0
echo zstd >/sys/block/zram0/comp_algorithm 2>/dev/null
echo 768M >/sys/block/zram0/disksize && mkswap /dev/zram0 >/dev/null && swapon -p 100 /dev/zram0
sysctl -qw vm.page-cluster=0 vm.swappiness=100
C
chmod 755 "$R"/etc/local.d/*.start

# start CASPIAN automatically on the screen, software rendering as a fallback
sed -i 's|^tty1::.*|tty1::respawn:/bin/login -f caspian|' "$R/etc/inittab"
cat >"$R/home/caspian/.profile" <<'C'
export PATH=/usr/local/bin:$PATH
# the music player keeps running (and is not compressed) in the background
export CASPIAN_NOFREEZE=caspian-music,caspian-music.desktop
if [ "$(tty)" = /dev/tty1 ]; then
    caspian-start || CASPIAN_PLATFORM=linuxfb caspian-start
    echo "CASPIAN stopped. Log: ~/.cache/caspian-shell.log"
fi
C
mkdir -p "$R/home/caspian/Music" "$R/home/caspian/Videos" "$R/home/caspian/Pictures" "$R/home/caspian/Downloads"
chroot "$R" chown -R caspian:caspian /home/caspian

# audio buffers, real-time priority, CPU governor, full animations
log "tuning audio and speed"
cp /etc/resolv.conf "$R/etc/resolv.conf"
chroot "$R" sh -s apply <"$src/pi3/tune.sh" >/dev/null 2>&1 || log "tuning reported an error"
rm -f "$R/etc/resolv.conf"
[ -f "$R/etc/pipewire/pipewire.conf.d/50-caspian.conf" ] || die "tuning was not applied"

# ---- 4) kernel, firmware, boot files
kver=$(ls "$R/lib/modules" | head -n1)
[ -n "$kver" ] || die "no kernel installed"
chroot "$R" mkinitfs -o /boot/initramfs-rpi "$kver" || die "mkinitfs failed"
dtb=$(find "$R/boot" "$R/usr/share" -name 'bcm2710-rpi-3-b.dtb' 2>/dev/null | head -n1)
[ -n "$dtb" ] || die "Pi 3 device tree not found"
d=$(dirname "$dtb")
if [ "$d" != "$R/boot" ]; then
    cp "$d"/*.dtb "$R/boot/"
    [ -d "$d/overlays" ] && mkdir -p "$R/boot/overlays" && cp "$d"/overlays/* "$R/boot/overlays/"
fi
[ -f "$R/boot/bootcode.bin" ] || retry add raspberrypi-bootloader-common || true

cat >"$R/boot/config.txt" <<'C'
arm_64bit=1
kernel=vmlinuz-rpi
initramfs initramfs-rpi followkernel
dtoverlay=vc4-kms-v3d
dtparam=audio=on
disable_overscan=1
C
echo 'root=/dev/mmcblk0p2 rootfstype=ext4 rootwait modules=ext4,mmc_block console=tty1 quiet' >"$R/boot/cmdline.txt"

for f in bootcode.bin start.elf fixup.dat vmlinuz-rpi initramfs-rpi \
    bcm2710-rpi-3-b.dtb overlays/vc4-kms-v3d.dtbo; do
    [ -s "$R/boot/$f" ] || die "missing boot file: $f"
done
[ -x "$R/usr/bin/caspian-shell" ] || die "caspian-shell missing from image"
[ -x "$R/usr/bin/caspian-browser" ] || die "caspian-browser missing from image"

sh "$src/pi3/mkimage.sh" "$R" "$out/caspian-pi3.img"
rm -rf "$R"
[ -n "${CASPIAN_PASSWORD:-}" ] || log "WARNING: password is 'caspian' - change it with: passwd"
log "DONE: $out/caspian-pi3.img.gz"
