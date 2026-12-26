#!/usr/bin/env bash
# One-shot self test: runs unit tests, lints the QML, starts the shell and
# every caspian app headless for a few seconds and collects every warning.
# Usage: tools/selftest.sh [build-dir]      (default: build-desktop)
# Send selftest.log back to get all problems fixed in one round.
set -u
cd "$(dirname "$0")/.."
B="${1:-build-desktop}"
LOG="$PWD/selftest.log"
: > "$LOG"
export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software
BAD='qml:|\.qml:[0-9]|ReferenceError|TypeError|is not defined|is not a type|Cannot assign|Unable to|module .* is not installed|Binding loop|Segmentation|Aborted|QObject::|undefined'

say() { printf '%s\n' "$*" | tee -a "$LOG"; }
section() { say ""; say "=== $* ==="; }

section "ctest"
(cd "$B" && ctest --output-on-failure 2>&1) | tee -a "$LOG" | tail -n 12

section "qmllint (optional)"
LINT="$(command -v qmllint6 || command -v qmllint || ls /usr/lib/qt6/bin/qmllint 2>/dev/null || true)"
if [ -n "$LINT" ]; then
  "$LINT" -I "$B" src/qml/*.qml apps/*.qml 2>&1 | grep -v "^$" >> "$LOG" || true
  say "qmllint output appended to the log"
else
  say "qmllint not installed - skipped"
fi

run_headless() {      # name seconds command...
  local name="$1" secs="$2"; shift 2
  section "run: $name (${secs}s)"
  timeout "$secs" "$@" >>"$LOG" 2>&1
  local rc=$?
  [ $rc -eq 124 ] && say "$name: stayed alive for ${secs}s  -> OK" || say "$name: exited early with code $rc  -> CHECK LOG"
}

[ -x "$B/caspian-shell" ] && run_headless shell 8 "$B/caspian-shell" --demo --no-lock
for a in calc notes files clock sms contacts gallery monitor music video calendar; do
  [ -x "$B/caspian-apps" ] && run_headless "apps/$a" 4 "$B/caspian-apps" "$a"
done

section "SUSPICIOUS LINES (unique)"
grep -E "$BAD" "$LOG" | sort -u | head -n 60 | tee -a /dev/null
echo
echo "Full log: $LOG"
