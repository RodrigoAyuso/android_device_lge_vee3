#!/system/bin/sh
# Isolated root diagnostic; not installed or invoked by the ROM.
set -u
probe=/data/local/tmp/vee3_fm_probe
if [ "$#" -lt 1 ] || [ "$#" -gt 3 ]; then
    echo "Usage: sh listen-test.sh <frequency-kHz> [baseline|soft|caf|analog|analog-codec] [1|2|3]" >&2
    exit 2
fi
case "${2:-baseline}" in
    baseline) mode=--listen-test ;;
    soft) mode=--listen-soft ;;
    caf) mode=--listen-caf ;;
    analog) mode=--listen-analog ;;
    analog-codec) mode=--listen-analog-codec ;;
    *) echo "Invalid profile (baseline|soft|caf|analog|analog-codec)." >&2; exit 2 ;;
esac
volume=${3:-1}
case "$volume" in
    1|2|3) ;;
    *) echo "Volume must be 1, 2 or 3." >&2; exit 2 ;;
esac
if [ "$(id -u)" != 0 ] || [ ! -x "$probe" ]; then
    echo "Root and the updated diagnostic binary are required." >&2
    exit 1
fi
if [ "$(settings get global airplane_mode_on)" != 1 ]; then
    echo "Enable airplane mode and close all media first." >&2
    exit 1
fi
case "$(cat /sys/class/switch/h2w/state 2>/dev/null)" in
    1|2) ;;
    *) echo "Connect wired headphones (keep them off your ears initially)." >&2; exit 1 ;;
esac
if [ "$(getprop init.svc.audioserver)" != running ]; then
    echo "Audioserver is not running; aborting without modifying it." >&2
    exit 1
fi
cleanup() {
    result=$?
    trap - 0
    # Do not interrupt service recovery with another interactive signal.
    trap '' HUP INT TERM
    start audioserver
    i=0
    while [ "$i" -lt 10 ]; do
        if [ "$(getprop init.svc.audioserver)" = running ]; then
            echo "Audioserver restored: running"
            exit "$result"
        fi
        sleep 1
        i=$((i + 1))
    done
    echo "Audioserver did not restart; run adb shell start audioserver or reboot." >&2
    exit 1
}
trap cleanup 0
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM
stop audioserver || exit 1
i=0
while [ "$(getprop init.svc.audioserver)" != stopped ]; do
    [ "$i" -lt 10 ] || { echo "Audioserver stop timed out." >&2; exit 1; }
    sleep 1
    i=$((i + 1))
done
echo "Audioserver stopped for isolated FM test."
"$probe" "$mode" "$1" "$volume"
exit $?
