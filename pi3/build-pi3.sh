#!/bin/sh
# Build a bootable CASPIAN image for Raspberry Pi 3:   sh pi3/build-pi3.sh
# Needs Docker (Linux / macOS / Windows-WSL), or run as root on 64-bit Alpine.
# Optional env: CASPIAN_PASSWORD  CASPIAN_WIFI_SSID  CASPIAN_WIFI_PSK  CASPIAN_SSH=1
#               CASPIAN_MIRROR=https://your-mirror/alpine   CASPIAN_IMAGE=alpine:3.25
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(dirname "$here")
if [ -f /etc/alpine-release ] && [ "$(uname -m)" = aarch64 ]; then
    exec sh "$here/inside.sh"
fi
command -v docker >/dev/null || { echo "Docker is not installed" >&2; exit 1; }
DOCKER=docker
docker info >/dev/null 2>&1 || DOCKER="sudo docker"
case "$(uname -m)" in
  aarch64|arm64) ;;
  *) echo ">> non-ARM computer: enabling emulation (the build will be much slower)"
     $DOCKER run --privileged --rm tonistiigi/binfmt --install arm64 ;;
esac
exec $DOCKER run --rm --platform linux/arm64 \
    -e CASPIAN_PASSWORD -e CASPIAN_WIFI_SSID -e CASPIAN_WIFI_PSK -e CASPIAN_SSH -e CASPIAN_MIRROR \
    -v "$root:/src" "${CASPIAN_IMAGE:-alpine:3.25}" sh /src/pi3/inside.sh
