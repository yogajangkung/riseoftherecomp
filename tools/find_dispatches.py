#!/usr/bin/env python3
"""List bctr's that look like a jump table (the count register comes from an indexed load) and have
no entry in the switch-table file: the recompiler would take each for a call through a pointer.

usage: find_dispatches.py <image.pe> <switch_tables.toml>
"""
import bisect, re, struct, sys

BASE = 0x82000000
image = open(sys.argv[1], "rb").read()
word = lambda a: struct.unpack_from(">I", image, a - BASE)[0]
bases = sorted(int(x, 16) for x in re.findall(r"base = 0x([0-9A-Fa-f]+)", open(sys.argv[2]).read()))
starts = sorted(struct.unpack_from(">I", image, o)[0] for o in range(0xAB000, 0xAB000 + 0x3D968, 8))
reg = lambda w, at: (w >> at) & 31
xo = lambda w: (w >> 1) & 0x3FF


def writer(a, r, reach=24):
    """The instruction before a that writes register r, of the forms a dispatch uses."""
    for at in range(a - 4, a - 4 * reach, -4):
        w = word(at)
        op = w >> 26
        if op == 31 and xo(w) in (23, 87, 279, 266) and reg(w, 21) == r:
            return at, w
        if op in (14, 15, 32) and reg(w, 21) == r:  # addi, addis, lwz
            return at, w
        if op in (21, 24) and reg(w, 16) == r:  # rlwinm, ori
            return at, w
    return None, None


def constant(a, r):
    """The address lis/addi (or lis/ori) leaves in r before a."""
    at, w = writer(a, r, 40)
    if w is None:
        return None
    if w >> 26 == 15 and reg(w, 16) == 0:
        return (w & 0xFFFF) << 16
    if w >> 26 == 14:
        low = (w & 0xFFFF) - ((w & 0x8000) << 1)
        high = constant(at, reg(w, 16))
        return None if high is None else (high + low) & 0xFFFFFFFF
    return None


def table_kind(a):
    for at in range(a - 4, a - 36, -4):
        w = word(at)
        if w >> 26 == 31 and xo(w) == 467 and (w >> 16) & 31 == 9:  # mtctr
            break
    else:
        return None
    at2, w2 = writer(at, reg(w, 21))
    if w2 is None or w2 >> 26 != 31:
        return None
    if xo(w2) == 266:  # add: a base and an offset read by byte or halfword
        for r in (reg(w2, 16), reg(w2, 11)):
            at3, w3 = writer(at2, r)
            if w3 is not None and w3 >> 26 == 21:
                at3, w3 = writer(at3, reg(w3, 21))
            if w3 is not None and w3 >> 26 == 31 and xo(w3) in (87, 279):
                return "offsets"
        return None
    if xo(w2) == 23:  # lwzx: addresses, a jump table if they stay in this function
        i = bisect.bisect_right(starts, a) - 1
        low, high = starts[i], starts[i + 1] if i + 1 < len(starts) else starts[i] + 0x10000
        for r in (reg(w2, 16), reg(w2, 11)):
            table = constant(at2, r)
            if table and BASE <= table < BASE + len(image) - 16:
                if all(low <= word(table + 4 * n) < high for n in range(3)):
                    return "addresses"
    return None


missing = []
for a in range(0x82170000, 0x82D0DB4C, 4):
    if word(a) != 0x4E800420:  # bctr
        continue
    kind = table_kind(a)
    if not kind:
        continue
    i = bisect.bisect_left(bases, a) - 1
    if i < 0 or a - bases[i] > 0x40:
        missing.append((a, kind))
print(f"{len(missing)} without a table")
for a, kind in missing:
    print(f"0x{a:08X} {kind}")
