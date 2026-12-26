#!/bin/sh
# CASPIAN on Pi 3: smoother audio and full-speed CPU.
#   doas sh tune.sh          apply (then reboot)
#   doas sh tune.sh undo     remove the changes
#   doas sh tune.sh report   only show diagnostics
[ "$(id -u)" = 0 ] || { echo "run with: doas sh $0"; exit 1; }
prof=/home/caspian/.profile
files="/etc/pipewire/pipewire.conf.d/50-caspian.conf
/etc/pipewire/pipewire-pulse.conf.d/50-caspian.conf
/etc/wireplumber/wireplumber.conf.d/50-caspian-alsa.conf
/etc/polkit-1/rules.d/51-caspian-rt.rules
/etc/local.d/30-performance.start"

report() {
    echo "--- diagnostics (send a photo of this)"
    echo "throttled: $(cat /sys/devices/platform/soc/soc:firmware/get_throttled 2>/dev/null || echo unknown)  (0 = power is fine)"
    echo "temp: $(cat /sys/class/thermal/thermal_zone0/temp 2>/dev/null)"
    echo "governor: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)"
    pid=$(pgrep -x caspian-shell | head -n1)
    [ -z "$pid" ] || tr '\0' '\n' <"/proc/$pid/environ" | grep -E '^(QT_QPA_PLATFORM|QT_QUICK_BACKEND|CASPIAN_)'
    grep -iE 'llvmpipe|swrast|software|linuxfb|underrun|xrun' /home/caspian/.cache/caspian-shell.log 2>/dev/null | tail -n 5
    free -m
}

case "${1:-apply}" in
report) report; exit 0 ;;
undo)
    for f in $files; do rm -f "$f"; done
    sed -i '/^export CASPIAN_ANIM_SCALE=/d' "$prof"
    echo "removed. reboot now."; exit 0 ;;
esac

report
for f in $files; do mkdir -p "$(dirname "$f")"; done

# bigger audio buffers: a slow CPU can refill them in time
cat >/etc/pipewire/pipewire.conf.d/50-caspian.conf <<'C'
context.properties = {
    default.clock.quantum     = 2048
    default.clock.min-quantum = 1024
}
C
cat >/etc/pipewire/pipewire-pulse.conf.d/50-caspian.conf <<'C'
pulse.properties = {
    pulse.min.quantum = 1024/48000
}
C
cat >/etc/wireplumber/wireplumber.conf.d/50-caspian-alsa.conf <<'C'
monitor.alsa.rules = [
  {
    matches = [ { node.name = "~alsa_output.*" } ]
    actions = {
      update-props = {
        api.alsa.period-size = 1024
        api.alsa.headroom = 8192
        session.suspend-timeout-seconds = 0
      }
    }
  }
]
C
# real-time priority for the sound server (needs internet once)
if apk add rtkit; then
    cat >/etc/polkit-1/rules.d/51-caspian-rt.rules <<'C'
polkit.addRule(function(action, subject) {
  if (action.id.indexOf("org.freedesktop.RealtimeKit1.") == 0 && subject.isInGroup("audio"))
    return polkit.Result.YES;
});
C
else
    echo "rtkit not installed (no internet?) - continuing without it"
fi

# run the CPU at full speed
cat >/etc/local.d/30-performance.start <<'C'
#!/bin/sh
for g in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    [ ! -w "$g" ] || echo performance >"$g"
done
exit 0
C
chmod 755 /etc/local.d/30-performance.start
/etc/local.d/30-performance.start

# keep every animation, at full length (also removes the old "off" setting)
sed -i '/^export CASPIAN_ANIM_SCALE=/d' "$prof"
sed -i '1i export CASPIAN_ANIM_SCALE=1' "$prof"
echo "done. now run: doas reboot"
