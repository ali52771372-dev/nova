#!/bin/sh
# mkimage.sh ROOTFS_DIR OUTPUT.img  (no loop devices or privileges needed)
set -eu
R=$1; img=$2
w=$(mktemp -d)
boot_mb=256
mkdir "$w/boot"
cp -r "$R/boot/." "$w/boot/"
rm -rf "${R:?}/boot"; mkdir "$R/boot"
used=$(du -sm "$R" | cut -f1)
root_mb=$((used + used / 4 + 400))

truncate -s ${boot_mb}M "$w/boot.fat"
mkfs.vfat -F 32 -n CASPIANBOOT "$w/boot.fat" >/dev/null
mcopy -i "$w/boot.fat" -s "$w"/boot/* ::/
truncate -s ${root_mb}M "$w/root.ext4"
mkfs.ext4 -q -F -L caspianroot -d "$R" "$w/root.ext4"
e2fsck -fn "$w/root.ext4" >/dev/null

rm -f "$img" "$img.gz"
truncate -s $((1 + boot_mb + root_mb))M "$img"
printf 'label: dos\nstart=2048, size=%s, type=c, bootable\nstart=%s, size=%s, type=83\n' \
    $((boot_mb * 2048)) $((2048 + boot_mb * 2048)) $((root_mb * 2048)) | sfdisk -q "$img"
dd if="$w/boot.fat" of="$img" bs=1M seek=1 conv=notrunc 2>/dev/null
dd if="$w/root.ext4" of="$img" bs=1M seek=$((1 + boot_mb)) conv=notrunc 2>/dev/null
rm -rf "$w"
gzip -f "$img"
(cd "$(dirname "$img")" && sha256sum "$(basename "$img").gz" >"$(basename "$img").gz.sha256")
