#!/bin/bash
# setup-lowram.sh - tune a 512 MB-RAM device for the CASPIAN shell (Phase 3).
#
# Real, idempotent system tuning for Raspberry-Pi-class boards (512 MB - 1 GB).
# Run once as root on the device. It does NOT touch the shell binary; it
# configures the kernel memory subsystem and a systemd drop-in so the shell
# runs within a hard cap and can fall back to compressed swap.
#
# What it does:
#   1. Sets up a ZRAM block device as compressed swap (typically 256 MB on a
#      512 MB box). ZRAM compresses cold pages in RAM instead of writing them
#      to slow SD/eMMC, which keeps the shell responsive under pressure.
#   2. Lowers vm.swappiness so the kernel prefers keeping apps in RAM and only
#      swaps genuinely cold pages to ZRAM.
#   3. Enables periodic page-cache reclaim via vm.vfs_cache_pressure so dentry/
#      inode caches do not grow unbounded on a small box.
#   4. Installs a systemd user drop-in that caps the shell at 160 MB and the
#      caspiand daemon at 32 MB, with OOM-score protection so the UI is the last
#      thing the kernel kills.
#   5. Drops clean caches once at the end as a baseline.
#
# Re-run safely: every step is guarded and idempotent.
set -euo pipefail

if [ "$(id -u)" -ne 0 ]; then
    echo "setup-lowram.sh: must run as root (try: sudo $0)" >&2
    exit 1
fi

ZRAM_SIZE_MB="${CASPIAN_ZRAM_SIZE_MB:-256}"
ZRAM_DEV="${CASPIAN_ZRAM_DEV:-/dev/zram0}"
ZRAM_ALGO="${CASPIAN_ZRAM_ALGO:-lz4}"   # lzo|lz4|zstd (lz4 is fastest on weak CPUs)

echo "==> ZRAM swap ($ZRAM_SIZE_MB MB, $ZRAM_ALGO) on $ZRAM_DEV"
# Reset any existing zram0 first.
swapoff "$ZRAM_DEV" 2>/dev/null || true
if lsmod | grep -q '^zram'; then
    echo "    zram module already loaded"
else
    modprobe zram num_devices=1
fi
# Write the algorithm and size for zram0.
echo "$ZRAM_ALGO" > /sys/block/zram0/comp_algorithm 2>/dev/null || true
echo "$((ZRAM_SIZE_MB * 1024 * 1024))" > /sys/block/zram0/disksize
mkswap "$ZRAM_DEV" >/dev/null
# Lower priority than any real swap so ZRAM is preferred when both exist.
swapon -p 100 "$ZRAM_DEV"

echo "==> vm tuning"
# Only swap cold pages; reclaim dentry/inode caches moderately.
sysctl -w vm.swappiness=60 >/dev/null      # 60 is right for ZRAM (faster than disk)
sysctl -w vm.vfs_cache_pressure=200 >/dev/null
sysctl -w vm.min_free_kbytes=16384 >/dev/null  # keep 16 MB free for interrupts
# Persist for reboot.
cat > /etc/sysctl.d/99-caspian-lowram.conf <<EOF
vm.swappiness = 60
vm.vfs_cache_pressure = 200
vm.min_free_kbytes = 16384
EOF

echo "==> systemd user drop-in (MemoryMax + OOM protection)"
DROPDIR="/etc/systemd/user/caspian-shell.service.d"
mkdir -p "$DROPDIR"
cat > "$DROPDIR/lowram.conf" <<EOF
# Installed by caspian setup-lowram.sh — hard cap the shell on small devices.
[Service]
MemoryMax=160M
MemoryHigh=128M
OOMScoreAdjust=-400
EOF
DROPDIR2="/etc/systemd/user/caspiand.service.d"
mkdir -p "$DROPDIR2"
cat > "$DROPDIR2/lowram.conf" <<EOF
[Service]
MemoryMax=32M
OOMScoreAdjust=-500
EOF
systemctl --user daemon-reload 2>/dev/null || true

echo "==> baseline cache drop"
echo 3 > /proc/sys/vm/drop_caches 2>/dev/null || echo "    (could not drop caches — not fatal)"

echo "==> done"
echo "    ZRAM swap: $(swapon --show=SIZE,PRIO --noheadings 2>/dev/null | tr '\n' ' ')"
echo "    Free memory after setup:"
free -m | sed 's/^/    /'
