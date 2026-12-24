#!/bin/bash
# Run the desktop build for a bounded time, with no network, in the build container.
#   tools/run_rottr.sh [seconds] [VAR=value ...]     default 30 seconds; the log is rottr/run.log
#   BIN=build-rottr-opt/rottr tools/run_rottr.sh ...  another build
#   tools/run_rottr.sh 0                             to play: until the window is closed (keys: KONTROL.md)
# The game folder (rottr/game/) holds links to the disc's files, which are mounted read-only:
# what the game writes stays in rottr/game/. ROTTR_DUMP names the folder of the disc's files.
# A window opens on this desktop (Wayland) unless ROTTR_HEADLESS=1.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
DUMP=${ROTTR_DUMP:-$ROOT/dump}
seconds=${1:-30}; [ $# -gt 0 ] && shift
mkdir -p "$ROOT/rottr/game"
for f in default.xex bigfile.000.nfo tr2.arg NxeArt movies "$DUMP"/bigfile*.tiger; do
    f=${f#"$DUMP"/}
    [ -e "$DUMP/$f" ] && ln -sfn "$DUMP/$f" "$ROOT/rottr/game/$f"
done
# Written beside the link and moved over it: writing through the link would change the dump.
display=()
if [ "${ROTTR_HEADLESS:-0}" != 1 ] && [ -n "${WAYLAND_DISPLAY:-}" ]; then
    display=(-e WAYLAND_DISPLAY="$WAYLAND_DISPLAY" -e XDG_RUNTIME_DIR=/tmp/xdg -e SDL_VIDEODRIVER=wayland
             -v "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY:/tmp/xdg/$WAYLAND_DISPLAY")
    [ -S "$XDG_RUNTIME_DIR/pulse/native" ] && display+=(-e PULSE_SERVER=unix:/tmp/pulse -e SDL_AUDIODRIVER=pulseaudio
             -v "$XDG_RUNTIME_DIR/pulse/native:/tmp/pulse")
fi
vars=(); for v in "$@"; do vars+=(-e "$v"); done
limit=(); [ "$seconds" -gt 0 ] && limit=(timeout -s KILL $((seconds + 30)))
docker run --rm --init --network none --user "$(id -u):$(id -g)" --group-add "$(stat -c %g /dev/dri/renderD128)" \
    --device /dev/dri -e HOME=/work/rottr/home -e MW2_RUN_SECONDS="$seconds" -e MW2_LOG_FILE=/work/rottr/run.log \
    "${display[@]}" "${vars[@]}" -v "$ROOT":/work -v "$DUMP:$DUMP:ro" -w /work rottr2-build:trixie \
    "${limit[@]}" "./${BIN:-build-rottr/rottr}" rottr/tu0/default.xex rottr/game
