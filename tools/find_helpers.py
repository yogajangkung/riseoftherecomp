#!/usr/bin/env python3
"""Find what a title's XenonRecomp config needs: the CRT register helpers (by the
byte patterns in XenonRecomp's README), setjmp/longjmp candidates, and the
exception handlers standing in front of functions (.pdata's exception flag).

usage: find_helpers.py <image.pe>   (the decompressed image, offset = va - 0x82000000)
"""
import collections, re, struct, sys

BASE = 0x82000000
HELPERS = {
    "restgprlr_14": "e9c1ff68", "savegprlr_14": "f9c1ff68",
    "restfpr_14": "c9ccff70", "savefpr_14": "d9ccff70",
    "restvmx_14": "3960fee07dcb60ce", "savevmx_14": "3960fee07dcb61ce",
    "restvmx_64": "3960fc00100b60cb", "savevmx_64": "3960fc00100b61cb",
    # f14 and f15 to or from the jmp_buf at r3.
    "setjmp?": "d9c30000d9e30008", "longjmp?": "c9c30000c9e30008",
}

def sections(d):
    pe = struct.unpack_from("<I", d, 0x3C)[0]
    n, opt = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
    out = {}
    for i in range(n):
        o = pe + 24 + opt + i * 40
        name = d[o:o + 8].rstrip(b"\0").decode()
        size, va = struct.unpack_from("<II", d, o + 8)
        out[name] = (va, size)
    return out

d = open(sys.argv[1], "rb").read()
s = sections(d)
text, text_size = s[".text"]
for name, pat in HELPERS.items():
    pat = bytes.fromhex(pat)
    hits = [m.start() for m in re.finditer(re.escape(pat), d[text:text + text_size]) if m.start() % 4 == 0]
    print(f"{name:14s}", " ".join(f"0x{BASE + text + h:08X}" for h in hits[:8]), f"({len(hits)})")

pdata, pdata_size = s[".pdata"]
handlers, functions = collections.Counter(), 0
for o in range(pdata, pdata + pdata_size, 8):
    begin, v = struct.unpack_from(">II", d, o)
    if not begin:
        continue
    functions += 1
    if v >> 31:
        handlers[struct.unpack_from(">I", d, begin - BASE - 8)[0]] += 1
print(f"pdata functions {functions}, with a handler {sum(handlers.values())}")
for h, c in handlers.most_common():
    print(f"handler 0x{h:08X} {c}")
