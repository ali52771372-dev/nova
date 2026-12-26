#!/bin/sh
# Test the built image on the CI runner (as root): file check, shell run, QEMU boot.
set -u
img=$(mktemp -d)/t.img; m=$(mktemp -d); b=$(mktemp -d)
gunzip -c out/caspian-pi3.img.gz >"$img"
loop=$(losetup -fP --show "$img")
mount "${loop}p2" "$m"; mount "${loop}p1" "$m/boot"
echo "== skipped packages:"; cat out/skipped-packages.txt
echo "== boot files:"; ls "$m/boot" | grep -E 'boot|start|fixup|vmlinuz|initramfs|config|cmdline|rpi-3'
echo "== services:"; ls "$m/etc/runlevels/default" "$m/etc/runlevels/sysinit"
echo "== run shell inside the image"
mount -t proc proc "$m/proc"
chroot "$m" su caspian -c 'cd; XDG_RUNTIME_DIR=/tmp QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software timeout 60 caspian-shell --demo --demo-size 480x854 --no-lock --screenshot /tmp/shot.png' 2>&1 | head -30
[ -s "$m/tmp/shot.png" ] && { echo "SHELL-OK"; cp "$m/tmp/shot.png" shot.png; } || echo "SHELL-FAIL"
echo "== browser"
ls -l "$m/usr/bin/caspian-browser" "$m/usr/bin/caspian-audio-output"
# a container, not chroot: WebKit's sandbox cannot be created inside a chroot
sysctl -w kernel.apparmor_restrict_unprivileged_userns=0 2>/dev/null
tar -C "$m" --exclude=./proc -c . | docker import - caspian-test >/dev/null
docker run --rm --privileged caspian-test /bin/su caspian -c 'cd; mkdir -p /tmp/rt; chmod 700 /tmp/rt; export XDG_RUNTIME_DIR=/tmp/rt
  gtk4-broadwayd :5 >/dev/null 2>&1 & sleep 2
  export GDK_BACKEND=broadway BROADWAY_DISPLAY=:5
  for u in about:blank https://example.com; do
    timeout 30 dbus-run-session caspian-browser $u >/tmp/b.log 2>&1; echo "browser [$u] exit=$? (124/143 = still running)"; tail -6 /tmp/b.log
  done'
rm -f "$m/tmp/shot.png"; pkill -f dbus-daemon.*caspian 2>/dev/null; sleep 2
cp "$m/boot/vmlinuz-rpi" "$m/boot/initramfs-rpi" "$m/boot/bcm2710-rpi-3-b.dtb" "$b/"
pkill -f "caspian-shell" 2>/dev/null; sync; umount -l "$m/proc"; umount "$m/boot" "$m" || umount -R -l "$m"; losetup -d "$loop"; sync
echo "== QEMU raspi3b boot"
truncate -s 4G "$img"
timeout 300 qemu-system-aarch64 -M raspi3b -display none -serial stdio -no-reboot \
    -kernel "$b/vmlinuz-rpi" -initrd "$b/initramfs-rpi" -dtb "$b/bcm2710-rpi-3-b.dtb" \
    -drive file="$img",format=raw,if=sd \
    -append "root=/dev/mmcblk0p2 rootfstype=ext4 rootwait modules=ext4,mmc_block earlycon=pl011,0x3f201000 console=ttyAMA1" >serial.log 2>&1
grep -aE 'OpenRC|Starting|ERROR|error|fail|panic|login|Mounting|resiz|mmcblk0' serial.log | head -60
echo "== last lines"; tail -15 serial.log
