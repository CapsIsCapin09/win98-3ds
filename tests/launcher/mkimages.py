#!/usr/bin/env python3
"""Makes the disk images for the launcher test: python3 mkimages.py OUTDIR BOOTMARK_HDD BOOTMARK_FDD"""
import os, struct, subprocess, sys

out, mark_hdd, mark_fdd = sys.argv[1], sys.argv[2], sys.argv[3]

def chs(lba, heads, spt):
    c = lba // (heads * spt); h = (lba // spt) % heads; s = lba % spt + 1
    if c > 1023: c, h, s = 1023, heads - 1, spt
    return bytes([h, ((c >> 2) & 0xC0) | s, c & 0xFF])

def mbr(code, ptype, start, count, heads, spt):
    m = bytearray(512)
    m[:min(len(code), 446)] = code[:446]
    entry = bytes([0x80]) + chs(start, heads, spt) + bytes([ptype]) + chs(start + count - 1, heads, spt) + struct.pack('<II', start, count)
    m[446:462] = entry
    m[510:512] = b'\x55\xaa'
    return bytes(m)

def blank(path, size):
    with open(path, 'wb') as f:
        f.truncate(size)

# FAT16 hard disk, 63 sectors x 16 heads x 130 cylinders, one partition at sector 63
def fat16_disk(path, heads=16, spt=63, cyl=130):
    size = heads * spt * cyl * 512
    blank(path, size)
    count = size // 512 - spt
    with open(path, 'r+b') as f:
        f.write(mbr(b'', 0x06, spt, count, heads, spt))
    subprocess.check_call(['mkfs.fat', '-F', '16', '--offset', str(spt), '-g', f'{heads}/{spt}', '-n', 'TESTDISK', path, str(count // 2)], stdout=subprocess.DEVNULL)
    hello = os.path.join(out, 'HELLO.TXT')
    with open(hello, 'w') as f:
        f.write('hello from the FAT16 disk\r\n')
    subprocess.check_call(['mcopy', '-i', f'{path}@@{spt * 512}', hello, '::HELLO.TXT'])
    os.remove(hello)

img = os.path.join(out, 'img')
fat16_disk(os.path.join(img, 'My Images', 'fat16 disk.img'))

# fixed VHD = raw image + 512-byte footer that starts with "conectix"
raw = open(os.path.join(img, 'My Images', 'fat16 disk.img'), 'rb').read()
with open(os.path.join(img, 'fixed.vhd'), 'wb') as f:
    f.write(raw + b'conectix' + bytes(504))

# hard disk that boots the marker code; 255 heads, partition type 0x0C (FAT32 LBA)
heads, spt, cyl = 255, 63, 20
p = os.path.join(img, 'boot255.img')
blank(p, heads * spt * cyl * 512)
with open(p, 'r+b') as f:
    f.write(mbr(open(mark_hdd, 'rb').read(), 0x0C, spt, heads * spt * cyl - spt, heads, spt))

# 1.44 MB floppy that boots the marker code
p = os.path.join(img, 'BOOT.IMA')
blank(p, 1474560)
code = bytearray(open(mark_fdd, 'rb').read()[:512]); code[510:512] = b'\x55\xaa'
with open(p, 'r+b') as f:
    f.write(code)

# FAT16 "superfloppy" (no partition table): geometry comes from the boot sector
p = os.path.join(img, 'Sub', 'superfloppy.img')
blank(p, 16 * 63 * 65 * 512)
subprocess.check_call(['mkfs.fat', '-F', '16', '-g', '16/63', p], stdout=subprocess.DEVNULL)

# images the launcher must refuse
blank(os.path.join(img, 'big.img'), 0x80000000)              # 2 GB
with open(os.path.join(img, 'dynamic.vhd'), 'wb') as f:     # dynamic VHD header
    f.write(b'conectix' + bytes(4 * 1024 * 1024))
with open(os.path.join(img, 'noboot.img'), 'wb') as f:      # no 55AA signature
    f.write(bytes(4 * 1024 * 1024))

# files the browser must hide or skip
open(os.path.join(img, 'readme.txt'), 'w').write('not an image\n')
open(os.path.join(img, '.hidden.iso'), 'w').write('hidden\n')
