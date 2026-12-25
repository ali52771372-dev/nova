#!/bin/sh
# Build a bootable NOVA image for Raspberry Pi 3:   sh pi3/build-pi3.sh
# Needs Docker (Linux / macOS / Windows-WSL), or run as root on 64-bit Alpine.
# Optional env: NOVA_PASSWORD  NOVA_WIFI_SSID  NOVA_WIFI_PSK  NOVA_SSH=1
#               NOVA_MIRROR=https://your-mirror/alpine   NOVA_IMAGE=alpine:3.25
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
    -e NOVA_PASSWORD -e NOVA_WIFI_SSID -e NOVA_WIFI_PSK -e NOVA_SSH -e NOVA_MIRROR \
    -v "$root:/src" "${NOVA_IMAGE:-alpine:3.25}" sh /src/pi3/inside.sh
