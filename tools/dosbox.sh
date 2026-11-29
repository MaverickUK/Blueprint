# Sourced by the other tools: finds DOSBox-X, and runs it with no window.
# (The host build takes -DEMO= rather than /DEMO= from bash: Git Bash on Windows turns
# anything starting with / into a path.)
if [ -z "${DOSBOX:-}" ]; then
    if command -v dosbox-x >/dev/null 2>&1; then DOSBOX=dosbox-x
    elif [ -x "$HOME/scoop/apps/dosbox-x/current/dosbox-x.exe" ]; then DOSBOX="$HOME/scoop/apps/dosbox-x/current/dosbox-x.exe"
    elif [ -x /Applications/dosbox-x.app/Contents/MacOS/dosbox-x ]; then DOSBOX=/Applications/dosbox-x.app/Contents/MacOS/dosbox-x
    else DOSBOX=dosbox-x
    fi
fi

dosbox_run() { # conf seconds: run headless, killing it if it takes longer than that
    # (-silent also leaves out the sound devices: no Sound Blaster here, only the speaker)
    local conf=$1 limit=$2 pid i
    "$DOSBOX" -silent -nogui -nomenu -conf "$(hostpath "$conf")" > "$(dirname "$conf")/dosbox.log" 2>&1 &
    pid=$!
    for i in $(seq 1 $((limit * 2))); do
        kill -0 "$pid" 2>/dev/null || return 0
        sleep 0.5
    done
    kill -9 "$pid" 2>/dev/null || true
    wait "$pid" 2>/dev/null || true
    echo "DOSBox-X took longer than ${limit}s; stopped it" >&2
}
