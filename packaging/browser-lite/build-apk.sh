#!/bin/sh
# Build caspian-browser-lite .apk. Run as root on Alpine (a Pi, or a container).
# Result: packaging/browser-lite/out/
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
[ -f /etc/alpine-release ] || { echo "this script must run on Alpine Linux" >&2; exit 1; }
[ "$(id -u)" = 0 ] || { echo "run as root" >&2; exit 1; }

apk add --no-cache alpine-sdk

work=$(mktemp -d)
src="$work/recipe/caspian-browser-lite-0.1.0"
mkdir -p "$src" "$here/out"
cp "$here/APKBUILD" "$work/recipe/"
cp -r "$root/browser-lite/app" "$root/browser-lite/engine" "$root/browser-lite/fonts" "$src/"
cp "$here/org.caspian.browser-lite.desktop" "$src/"
cd "$work/recipe"
tar czf caspian-browser-lite-0.1.0.tar.gz caspian-browser-lite-0.1.0
rm -rf caspian-browser-lite-0.1.0

abuild-keygen -a -n
cp "$HOME"/.config/abuild/*.rsa.pub "$HOME"/.abuild/*.rsa.pub /etc/apk/keys/ 2>/dev/null || true
abuild -F checksum
REPODEST="$work/repo" abuild -F -r
find "$work/repo" -name '*.apk' -exec cp {} "$here/out/" \;
rm -rf "$work"
echo "Done:"; ls -l "$here/out"
