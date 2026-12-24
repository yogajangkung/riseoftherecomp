#!/bin/bash
# Run headless, stop after <seconds> and print every thread's stack with gdb (log: rottr/run.log).
#   tools/stacks_rottr.sh [seconds]        default 20
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
DUMP=${ROTTR_DUMP:-$ROOT/dump}
seconds=${1:-20}
docker run --rm --network none --user "$(id -u):$(id -g)" --group-add "$(stat -c %g /dev/dri/renderD128)" \
    --device /dev/dri -e HOME=/work/rottr/home -e MW2_LOG_FILE=/work/rottr/run.log -e MW2_LOG_TIME=1 \
    -v "$ROOT":/work -v "$DUMP:$DUMP:ro" -w /work rottr2-build:trixie \
    timeout -s KILL $((seconds + 60)) timeout --foreground -s INT "$seconds" gdb -q -batch \
    -ex 'handle SIGSEGV SIGUSR1 SIGUSR2 SIGPIPE nostop noprint pass' -ex run \
    -ex 'thread apply all bt 14' -ex kill --args ./build-rottr/rottr rottr/tu0/default.xex rottr/game
