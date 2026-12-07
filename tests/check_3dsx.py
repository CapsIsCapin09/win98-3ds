#!/usr/bin/env python3
"""Checks that Luma3DS's loader can load .3dsx files.

usage: tests/check_3dsx.py dosbox-3ds-*.3dsx

Re-runs the relocation pass of Luma3DS's loader (Ldr_CodesetFrom3dsx in
sysmodules/loader/source/3dsx.c). A word an absolute relocation patches must
have 0 in its top 4 bits, and a word a relative relocation patches 0 or 1.
Luma's loader stops at any other value and the 3DS shows "An exception
occurred" in the "loader" process (R0 = D96077FA), so the app never starts.

GCC can cause this: when code stores "instruction bits + symbol address" in
one constant, that constant can't be relocated (see HIDE_ADDRESS in
src/cpu/core_dynrec/risc_armv4le-o3.h). Exits with 1 if any file has such a
relocation.
"""
import struct
import sys

BASE = 0x00100000


def page(x):
    return (x + 0xFFF) & ~0xFFF


def check(path):
    d = open(path, 'rb').read()
    magic, hsz, rsz, fmt, flags, code, ro, data, bss = struct.unpack_from('<4sHHIIIIII', d, 0)
    if magic != b'3DSX':
        print(path, 'is not a .3dsx file')
        return False
    sizes = [page(code), page(ro), page(data)]
    starts = [0, sizes[0], sizes[0] + sizes[1]]
    mem = bytearray(sum(sizes))
    off = hsz
    ntab = rsz // 4
    tables = []
    for _ in range(3):
        tables.append(struct.unpack_from('<%dI' % ntab, d, off))
        off += rsz
    mem[0:code] = d[off:off + code]
    off += code
    mem[starts[1]:starts[1] + ro] = d[off:off + ro]
    off += ro
    mem[starts[2]:starts[2] + data - bss] = d[off:off + data - bss]
    off += data - bss

    bad = {}
    for seg in range(3):
        for kind in range(ntab):
            pos = starts[seg] // 4
            end = (starts[seg] + sizes[seg]) // 4
            for _ in range(tables[seg][kind]):
                skip, patch = struct.unpack_from('<HH', d, off)
                off += 4
                if pos >= end:
                    continue
                pos += skip
                for _ in range(patch):
                    if pos >= end:
                        break
                    word = struct.unpack_from('<I', mem, pos * 4)[0]
                    sub = word >> 28
                    if (kind == 0 and sub != 0) or (kind == 1 and sub not in (0, 1)):
                        bad.setdefault((seg, kind, sub), []).append((BASE + pos * 4, word))
                    pos += 1

    print(path, 'ok' if not bad else 'Luma3DS CAN\'T LOAD THIS:')
    for (seg, kind, sub), lst in sorted(bad.items()):
        print('  %s segment, %s relocation, top bits %d: %d words, e.g. %s' % (
            ['code', 'rodata', 'data'][seg], ['absolute', 'relative'][kind], sub, len(lst),
            ', '.join('%08X=%08X' % x for x in lst[:4])))
    if bad:
        print('  Find the code with: arm-none-eabi-addr2line -e <the .elf> <address>')
    return not bad


if __name__ == '__main__':
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(2)
    results = [check(p) for p in sys.argv[1:]]
    sys.exit(0 if all(results) else 1)
