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
chroot "$m" sh -c 'command -v Xwayland >/dev/null && echo XWAYLAND-OK || echo XWAYLAND-FAIL'
chroot "$m" su caspian -c 'cd; XDG_RUNTIME_DIR=/tmp QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software timeout 60 caspian-shell --demo --demo-size 480x854 --no-lock --screenshot /tmp/shot.png' 2>&1 | head -30
[ -s "$m/tmp/shot.png" ] && { echo "SHELL-OK"; cp "$m/tmp/shot.png" shot.png; } || echo "SHELL-FAIL"
echo "== apps, browser and memory compression (in a container)"
# a container, not chroot: WebKit's sandbox cannot be created inside a chroot
sysctl -w kernel.apparmor_restrict_unprivileged_userns=0 2>/dev/null
# swap for the page-out test
fallocate -l 1G /mnt/t.swap && chmod 600 /mnt/t.swap && mkswap /mnt/t.swap >/dev/null && swapon /mnt/t.swap
tar -C "$m" --exclude=./proc -c . | docker import - caspian-test >/dev/null
cat >ct.sh <<'T'
cd; mkdir -p /tmp/rt; chmod 700 /tmp/rt; export XDG_RUNTIME_DIR=/tmp/rt
for a in calc music files sms; do
  QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software timeout 60 caspian-apps $a --screenshot /tmp/$a.png >/tmp/$a.log 2>&1
  [ -s /tmp/$a.png ] && echo "APP-OK $a" || { echo "APP-FAIL $a"; tail -3 /tmp/$a.log; }
done
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software timeout 10 caspian-terminal >/tmp/term.log 2>&1
[ $? = 143 ] && echo "APP-OK terminal" || { echo "APP-FAIL terminal"; tail -3 /tmp/term.log; }
timeout 60 mpv --hwdec=v4l2m2m-copy --profile=fast --vo=null --ao=null --input-conf=/usr/share/caspian/mpv-input.conf --length=2 "av://lavfi:testsrc=size=640x360" >/tmp/mpv.log 2>&1 && echo "MPV-OK" || { echo "MPV-FAIL"; tail -5 /tmp/mpv.log; }
echo "== SDK"
caspian doctor >/tmp/doctor.txt 2>&1; echo "SDK-DOCTOR $?"
caspian check /usr/share/caspian/sdk/examples/todo >/tmp/check.txt 2>&1 && echo "SDK-CHECK-OK" || { echo "SDK-CHECK-FAIL"; cat /tmp/check.txt; }
export XDG_DATA_HOME=/tmp/sdk-data
for n in hello todo paddle cpu-temp db-demo bounce; do
  caspian pack /usr/share/caspian/sdk/examples/$n -o /tmp/$n.capp >/dev/null && caspian install --allow-unsigned /tmp/$n.capp >/dev/null &&
  QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software timeout 60 caspian-run $n --screenshot /tmp/sdk-$n.png >/tmp/sdk-$n.log 2>&1
  if [ -s /tmp/sdk-$n.png ] && ! grep -qE 'unavailable|TypeError|ReferenceError' /tmp/sdk-$n.log; then echo "SDK-OK $n"; else echo "SDK-FAIL $n"; tail -5 /tmp/sdk-$n.log; fi
done
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software timeout 60 caspian-run --install /tmp/todo.capp --screenshot /tmp/sdk-inst.png >/tmp/inst.log 2>&1
grep -qE 'unavailable|TypeError|ReferenceError' /tmp/inst.log && { echo "SDK-FAIL installer"; tail -5 /tmp/inst.log; } || echo "SDK-OK installer"
caspian remove hello && [ "$(caspian list | grep -c hello)" = 0 ] && echo "SDK-OK remove" || echo "SDK-FAIL remove"
# sandbox: a backend without network must not reach localhost
if command -v bwrap >/dev/null && bwrap --ro-bind / / --unshare-net --dev /dev --proc /proc python3 -c "import socket; socket.create_connection(('127.0.0.1', 9), timeout=1)" 2>/dev/null; then
  echo "SANDBOX-FAIL network not isolated"
elif command -v bwrap >/dev/null; then
  echo "SANDBOX-OK network isolated"
else
  echo "SANDBOX-FAIL bubblewrap missing"
fi
unset XDG_DATA_HOME
gtk4-broadwayd :5 >/dev/null 2>&1 & sleep 2
export GDK_BACKEND=broadway BROADWAY_DISPLAY=:5
dbus-run-session sh -c '
  caspian-browser https://example.com >/tmp/b.log 2>&1 & sleep 25
  pid=$(pgrep -x caspian-browser | head -n1)
  [ -n "$pid" ] || { echo "BROWSER-FAIL not running"; tail -8 /tmp/b.log; exit 1; }
  echo "BROWSER-OK running"
  # only the browser and its children (never this test shell)
  tree() { echo $1; for c in $(pgrep -P $1); do tree $c; done; }
  stop() { for p in $(tree $pid); do kill -$1 $p 2>/dev/null; done; }
  stop STOP
  doas -n /usr/bin/caspian-compress $pid; echo "compress exit=$?"
  stop CONT; sleep 8
  kill -0 $pid && echo "RESUME-OK" || { echo "RESUME-FAIL"; tail -8 /tmp/b.log; }
  kill $pid; sleep 2
  echo "saved tabs:"; cat ~/.local/share/caspian-browser/tabs
  caspian-browser >/tmp/b2.log 2>&1 & sleep 15
  pgrep -x caspian-browser >/dev/null && echo "RESTORE-RUN-OK" || tail -8 /tmp/b2.log
  grep -c example.com ~/.local/share/caspian-browser/tabs
  pkill -x caspian-browser
'
T
timeout 420 docker run --name ct --rm -i --privileged caspian-test /bin/su caspian -s /bin/sh <ct.sh >ct.log 2>&1
rc=$?; docker rm -f ct >/dev/null 2>&1
grep -vE 'WARNING|dbus-daemon|SpiRegistry|^$' ct.log
[ $rc = 0 ] || echo "CONTAINER-TEST exit=$rc"
swapoff /mnt/t.swap; rm -f /mnt/t.swap
rm -f "$m/tmp/shot.png"; pkill -f dbus-daemon.*caspian 2>/dev/null; sleep 2
cp "$m/boot/vmlinuz-rpi" "$m/boot/initramfs-rpi" "$m/boot/bcm2710-rpi-3-b.dtb" "$b/"
pkill -f "caspian-shell" 2>/dev/null; sync; umount -l "$m/proc"; umount "$m/boot" "$m" || umount -R -l "$m"; losetup -d "$loop"; sync
echo "== QEMU raspi3b boot"
truncate -s 4G "$img"
# test copy only: show which boot script fails and what swap exists afterwards
loop=$(losetup -fP --show "$img"); mount "${loop}p2" "$m"
echo 'rc_verbose=yes' >>"$m/etc/conf.d/local"
printf '#!/bin/sh\n{ echo SWAPS-BEGIN; cat /proc/swaps /sys/block/zram0/comp_algorithm; echo SWAPS-END; } >/dev/console 2>&1\n' >"$m/etc/local.d/99-report.start"
chmod 755 "$m/etc/local.d/99-report.start"
umount "$m"; losetup -d "$loop"
timeout 300 qemu-system-aarch64 -M raspi3b -display none -serial stdio -no-reboot \
    -kernel "$b/vmlinuz-rpi" -initrd "$b/initramfs-rpi" -dtb "$b/bcm2710-rpi-3-b.dtb" \
    -drive file="$img",format=raw,if=sd \
    -append "root=/dev/mmcblk0p2 rootfstype=ext4 rootwait modules=ext4,mmc_block earlycon=pl011,0x3f201000 console=ttyAMA1" >serial.log 2>&1
grep -aE 'OpenRC|Starting|ERROR|error|fail|panic|login|Mounting|resiz|mmcblk0' serial.log | head -60
echo "== boot scripts and swap"
grep -aE 'Executing|local\.d|\.start|zram|mkswap|swapon|sysctl:' serial.log | head -30
sed -n '/SWAPS-BEGIN/,/SWAPS-END/p' serial.log
echo "== last lines"; tail -15 serial.log
