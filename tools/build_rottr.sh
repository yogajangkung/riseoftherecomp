#!/bin/bash
# The desktop build of Rise of the Tomb Raider, in the rottr2-build container (tools/rottr_build.Dockerfile):
# the runtime and ppc_rottr/ linked into build-rottr/. No ThinLTO or PGO: bring-up, not measurement.
#   tools/build_rottr.sh [ninja arguments]    default: the game (target mw2, output rottr), not the launcher
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp -e JOBS="${JOBS:-8}" -v "$ROOT":/work -w /work rottr2-build:trixie bash -c "
    set -e
    [ -f build-rottr/build.ninja ] || cmake -B build-rottr -S . -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
        -DMW2_TITLE=rottr -DMW3_RECOMP_ONLY=ON -DMW3_LINK_PROBE=ON -DMW2_LTO=OFF -DMW2_PGO=OFF -DBUILD_TESTING=OFF
    ninja -C build-rottr -j\$JOBS ${*:-mw2}"
