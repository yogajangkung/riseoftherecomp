#!/bin/bash
# Rise of the Tomb Raider: XEX -> jump tables -> recompiled C++ (ppc_rottr/), in the clang 19
# container. The same steps as tools/recomp_mw3.sh. Input: rottr/tu0/default.xex.
#   tools/recomp_rottr.sh          recompile (the switch tables are kept)
#   tools/recomp_rottr.sh tables   also run XenonAnalyse again
#   tools/recomp_rottr.sh check    compile ppc_rottr/ and list what it still needs from a runtime
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
XENON_COMMIT=ddd128bcca99fe8bfbb99bea583c972351fa6ace   # as build.sh
if [ ! -d XenonRecomp ]; then
    git clone --recursive https://github.com/hedge-dev/XenonRecomp.git
    git -C XenonRecomp checkout -q "$XENON_COMMIT"
    git -C XenonRecomp submodule update --init --recursive
    git -C XenonRecomp apply "$ROOT/patches/xenonrecomp-mw2.patch" "$ROOT/patches/xenonrecomp-rottr.patch"
fi
run() { docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp -v "$ROOT":/work -w /work xbox360-build:clang19 bash -c "$1"; }
if [ "${1:-}" = check ]; then
    run 'set -e; rm -rf build-rottr/check; mkdir -p build-rottr/check
      F="-std=c++20 -O1 -march=x86-64-v2 -fwrapv -w -DROTTR_TITLE=1 -Ippc_rottr -IXenonRecomp/thirdparty/simde -include runtime/mmio_hook.h"
      ls ppc_rottr/*.cpp runtime/recomp/ppc_extra_instructions.cpp | xargs -P"${JOBS:-6}" -I{} sh -c "clang++ $F -c {} -o build-rottr/check/\$(basename {} .cpp).o || exit 255"
      ld -r -o build-rottr/check/all.o build-rottr/check/*.o
      nm -u build-rottr/check/all.o | awk "{print \$NF}" > build-rottr/check/undefined.txt'
    U=build-rottr/check/demangled.txt
    c++filt < build-rottr/check/undefined.txt | sed 's/(.*//' > $U
    echo "objects: $(ls build-rottr/check/*.o | grep -vc all.o)"
    echo "undefined: $(wc -l < $U) (kernel imports: $(grep '^__imp__' $U | grep -vc 'sub_' || true), guest functions: $(grep -c 'sub_' $U || true), hooks: $(grep -c '^Ppc[^_]' $U || true))"
    echo "other: $(grep -vE '^__imp__|sub_' $U | tr '\n' ' ')"
    exit 0
fi
run 'cmake -B XenonRecomp/build -S XenonRecomp -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ >/dev/null && ninja -C XenonRecomp/build >/dev/null'
[ -f rottr/tu0/default.pe ] || run 'python3 tools/xexdump.py rottr/tu0/default.xex rottr/tu0/default.pe >/dev/null'
if [ "${1:-}" = tables ] || [ ! -f config/rottr_switch_tables.toml ]; then
    run 'XenonRecomp/build/XenonAnalyse/XenonAnalyse rottr/tu0/default.xex config/rottr_switch_tables.toml >/dev/null &&
         MW2_TITLE=rottr python3 tools/intext_switch_tables.py'
    run 'python3 tools/find_dispatches.py rottr/tu0/default.pe config/rottr_switch_tables.toml'
fi
# XenonRecomp crashes, rather than complaining, when its output directory is missing.
rm -rf ppc_rottr && mkdir -p ppc_rottr
LOG=XenonRecomp/recomp.log
run 'cd config && ../XenonRecomp/build/XenonRecomp/XenonRecomp ROTTR.toml ../XenonRecomp/XenonUtils/ppc_context.h' > "$LOG" 2>&1
run 'export MW2_TITLE=rottr; python3 tools/genshared.py >/dev/null && python3 tools/gen_kernel_stubs.py'
echo "switch-case errors: $(grep -c 'trying to jump outside function' "$LOG" || true)"
echo "unrecognized instructions: $(grep -c 'Unrecognized instruction' "$LOG" || true)"
echo "files: $(ls ppc_rottr | wc -l)  (log: $LOG)"
