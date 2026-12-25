#!/bin/sh
set -eu

if ! command -v apt-get >/dev/null 2>&1; then
    echo "This helper currently supports Debian/Ubuntu based systems (apt)." >&2
    exit 1
fi

sudo apt-get update
sudo apt-get install -y pkg-config libvterm-dev
echo "Terminal development dependency installed."
