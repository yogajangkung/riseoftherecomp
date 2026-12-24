#!/bin/bash
# Disassemble guest addresses of the title's image: tools/dis.sh 0x829DFF30 [0x829DFFF0]
# (llvm-objdump in the build container; labels are the guest addresses).
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
start=$(($1)); end=$((${2:-$1 + 0x60}))
docker run --rm --user "$(id -u):$(id -g)" -v "$ROOT":/work:ro -w /tmp xbox360-build:clang19 bash -c "
    dd if=/work/rottr/tu0/default.pe of=c.bin bs=4 skip=$(((start - 0x82000000) / 4)) count=$(((end - start) / 4 + 1)) status=none
    /usr/lib/llvm-19/bin/llvm-objcopy -I binary -O elf64-powerpc --rename-section .data=.text,code c.bin c.elf
    /usr/lib/llvm-19/bin/llvm-objdump -d --no-show-raw-insn --mcpu=ppc64 c.elf" |
python3 -c "
import re, sys
start = $start
for line in sys.stdin:
    m = re.match(r'\s*([0-9a-f]+):\s+(.*)', line)
    if m:
        text = re.sub(r'\s*<[^>]*>', '', m.group(2)).replace('\t', ' ')
        b = re.match(r'(b\w*(?: [^0]*?)?) 0x([0-9a-f]+)$', text)
        if b:  # branch targets are offsets into the slice
            text = '%s 0x%08X' % (b.group(1), (start + int(b.group(2), 16)) & 0xFFFFFFFF)
        print('%08X  %s' % (start + int(m.group(1), 16), text))
"
