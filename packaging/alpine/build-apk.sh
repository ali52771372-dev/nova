#!/bin/sh
# Build caspian-shell .apk. Run as root on Alpine (a Pi, or a container).
# Result: packaging/alpine/out/
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
[ -f /etc/alpine-release ] || { echo "this script must run on Alpine Linux" >&2; exit 1; }
[ "$(id -u)" = 0 ] || { echo "run as root" >&2; exit 1; }

apk add --no-cache alpine-sdk

work=$(mktemp -d)
mkdir -p "$work/recipe/caspian-shell-2.0.0" "$here/out"
cp "$here/APKBUILD" "$work/recipe/"
(cd "$root" && tar cf - CMakeLists.txt src apps data tests sdk) | tar xf - -C "$work/recipe/caspian-shell-2.0.0"
cd "$work/recipe"
tar czf caspian-shell-2.0.0.tar.gz caspian-shell-2.0.0
rm -rf caspian-shell-2.0.0

# No -i: it needs doas/sudo. We are root, so install the public key ourselves.
abuild-keygen -a -n
cp "$HOME"/.config/abuild/*.rsa.pub "$HOME"/.abuild/*.rsa.pub /etc/apk/keys/ 2>/dev/null || true
abuild -F checksum
REPODEST="$work/repo" abuild -F -r
find "$work/repo" -name '*.apk' -exec cp {} "$here/out/" \;
rm -rf "$work"
echo "Done:"; ls -l "$here/out"
