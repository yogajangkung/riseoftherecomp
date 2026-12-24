#!/bin/bash
# The desktop build of Rise of the Tomb Raider, in the rottr2-build container (tools/rottr_build.Dockerfile):
# the runtime and ppc_rottr/ linked into build-rottr/. No ThinLTO or PGO: bring-up, not measurement.
#   OPT=1 tools/build_rottr.sh                the build to play: build-rottr-opt/, ThinLTO and no diagnostics
#   PHONE=1 tools/build_rottr.sh              build-rottr-phone/: the renderer with the limits it has on a phone
#   tools/build_rottr.sh [ninja arguments]    default: the game (target mw2, output rottr), not the launcher
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
dir=build-rottr; lto=OFF; diagnostics=ON; phone=OFF
[ "${OPT:-0}" = 1 ] && dir=build-rottr-opt && lto=ON && diagnostics=OFF
mount=()
if [ "${PHONE:-0}" = 1 ]; then
    # From a copy of the other build, under its name in the container: only the runtime differs, not the title's code.
    phone=ON
    [ -d "$ROOT/build-rottr-phone" ] || { cp -a "$ROOT/build-rottr" "$ROOT/build-rottr-phone"; rm "$ROOT/build-rottr-phone/build.ninja"; }
    mount=(-v "$ROOT/build-rottr-phone:/work/build-rottr")
fi
docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp -e JOBS="${JOBS:-8}" -v "$ROOT":/work "${mount[@]}" -w /work rottr2-build:trixie bash -c "
    set -e
    [ -f $dir/build.ninja ] || cmake -B $dir -S . -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_AR=/usr/bin/llvm-ar-19 -DCMAKE_RANLIB=/usr/bin/llvm-ranlib-19 \
        -DMW2_TITLE=rottr -DMW3_RECOMP_ONLY=ON -DMW3_LINK_PROBE=ON -DMW2_LTO=$lto -DMW2_DIAGNOSTICS=$diagnostics -DMW2_PHONE_LIMITS=$phone -DMW2_PGO=OFF -DBUILD_TESTING=OFF
    ninja -C $dir -j\$JOBS ${*:-mw2}"
