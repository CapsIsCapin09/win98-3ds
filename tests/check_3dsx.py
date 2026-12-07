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
src/cpu/core_dynrec/risc_armv4le-o3.h).

It also looks for ARM "svc 0x91" and "svc 0x93" (Luma3DS's
svcFlushDataCacheRange and svcInvalidateInstructionCacheRange). They repeat
the cache operation on the other CPU cores, where the address belongs to
another process, and the kernel crashes with a data abort on core 1 or 2
(see src/platform/ctr/ctr_cache.s).

Exits with 1 if any file has either problem.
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
    code_bytes = d[off:off + code]
    mem[0:code] = code_bytes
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

    svcs = []
    for i in range(0, len(code_bytes) - 3, 4):
        word = struct.unpack_from('<I', code_bytes, i)[0]
        if word in (0xEF000091, 0xEF000093):
            svcs.append((BASE + i, word & 0xFF))

    print(path, 'ok' if not bad and not svcs else 'PROBLEMS:')
    for (seg, kind, sub), lst in sorted(bad.items()):
        print('  Luma3DS can\'t load this: %s segment, %s relocation, top bits %d: %d words, e.g. %s' % (
            ['code', 'rodata', 'data'][seg], ['absolute', 'relative'][kind], sub, len(lst),
            ', '.join('%08X=%08X' % x for x in lst[:4])))
    for addr, num in svcs:
        print('  svc 0x%02X at %08X: crashes the kernel on another core' % (num, addr))
    if bad or svcs:
        print('  Find the code with: arm-none-eabi-addr2line -e <the .elf> <address>')
    return not bad and not svcs


if __name__ == '__main__':
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(2)
    results = [check(p) for p in sys.argv[1:]]
    sys.exit(0 if all(results) else 1)
