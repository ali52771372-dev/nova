#!/data/data/com.termux/files/usr/bin/sh
# CASPIAN SDK test kit for Termux (Android). It does not run the shell or QML
# screens; it tests what does not need a screen:
#   - the `caspian` tool: new, check, pack, keygen, sign, doctor
#   - the Python and C++ backends of the example apps
#
#   sh setup-termux.sh        (run from the SDK folder, with internet)
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
dest="$HOME/caspian-sdk"

pkg update -y
pkg install -y python openssl-tool

rm -rf "$dest"
mkdir -p "$dest"
cp -r "$here"/. "$dest"/
ln -sf "$dest/cli/caspian" "$PREFIX/bin/caspian"
chmod 755 "$dest/cli/caspian"

echo "== caspian doctor"
caspian doctor || true
echo "== example checks"
for app in "$dest"/examples/*/; do
    caspian check "$app" >/dev/null 2>&1 && echo "ok   $(basename "$app")" || echo "FAIL $(basename "$app")"
done
echo "== backend checks"
python3 "$dest/termux/backend_check.py" "$dest/examples"
echo "== unit tests"
python3 -I -m unittest discover -s "$dest/tests"
echo
echo "Done. Your own app: caspian new myapp && caspian pack myapp"
echo "Running the screens (caspian run) needs the CASPIAN shell on Linux; it is not part of Termux."
