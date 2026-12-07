# win98-3ds

Goal: run Windows 98 on a New 3DS (XL) faster than stock DOSBox does.
This is MrHuu's [dosbox-3ds](https://github.com/MrHuu/dosbox-3ds) (DOSBox SVN
r4483) with the changes below, on the `win98-speedup` branch.

## Changes

- **Faster JIT on the 3DS.**
  - Only the newly compiled x86 code is flushed from the CPU cache, not the
    whole cache after every block. It runs per cache line on the current
    core through Luma3DS's svcCustomBackdoor (`src/platform/ctr/ctr_cache.s`).
    Luma's svcFlushDataCacheRange/svcInvalidateInstructionCacheRange
    (0x91/0x93) must not be used: they repeat the operation on the other
    cores, in another process's address space, and the kernel crashed with a
    data abort on core 1 or 2 (kit 4). Build flag: `CTR_FAST_FLUSH`.
  - The dynrec now uses the full ARM-mode backend. Before, GCC's
    `__THUMB_INTERWORK__` always selected the Thumb backend, and the ARMv6
    paths in `risc_armv4le-o3.h` had ARMv7-only instructions (movw/movt,
    bfi/bfc) that the 3DS's ARM11 can't run. Build flag: `CTR_DYNREC_ARM`.
    `HIDE_ADDRESS` in that file stops GCC from folding instruction bits into
    an address constant, which Luma3DS's loader can't relocate (it crashed
    with an exception in the "loader" process before kit 4).
- **Launcher** on the bottom screen at startup. It browses the SD card and:
  - boots hard disk and floppy images, or opens a DOS prompt with a disk on
    C:/A: and an .iso on D:
  - boots an .iso's El Torito startup floppy, with a hard disk attached
  - makes new FAT16 hard disk images (256 MB to 2 GB, with MBR boot code)
  - runs DOS programs (.com/.exe/.bat) with their folder as C:

  Files: `src/platform/ctr/ctr_launcher*.{cpp,h}`, `src/platform/ctr/launcher/`.
  `[sdl] launcher=false` turns it off.
- **Fast CPU settings by default** on the 3DS: core=dynamic and cycles=max.
  `auto`, the old default written into existing config files, counts as not
  chosen; any other value is kept.
- No "Mapper file not found" error at startup when no button layout has been
  saved yet (the default buttons are used, as before). The error still
  shows when "load" is tapped in the mapper screen.
- Builds with current devkitARM (GCC 16).

How to use it, and Windows 98 install steps: `docs/win98-3ds/test-kit-5-README.txt`.

## Building

Needs devkitPro's devkitARM and libctru, plus the 3DS SDL 1.2 port
(the `devkitpro/devkitarm` Docker image has them). The test kits contain
three builds:

```sh
make -f Makefile.ctr BUILD=build-original  TARGET=dosbox-3ds-original  APP_TITLE="DOSBox 1 original"
make -f Makefile.ctr BUILD=build-fastflush TARGET=dosbox-3ds-fastflush APP_TITLE="DOSBox 2 fast flush" EXTRA_DEFS="-DCTR_FAST_FLUSH"
make -f Makefile.ctr BUILD=build-armjit    TARGET=dosbox-3ds-armjit    APP_TITLE="DOSBox 3 ARM JIT"    EXTRA_DEFS="-DCTR_FAST_FLUSH -DCTR_DYNREC_ARM"
```

Each makes a `.3dsx` for the Homebrew Launcher. Versions 2 and 3 need Luma3DS.
Then check that Luma3DS can load them:

```sh
tests/check_3dsx.py dosbox-3ds-*.3dsx
```

## Tests (on a Linux PC)

- `tests/gen_cputest.py` generates CPUTEST.COM, which runs random x86
  instructions and prints a hash. Running it in an ARM Linux build of this
  tree under qemu-arm gave the same hash with the interpreter, the Thumb JIT
  and the ARM JIT, and a deliberately broken JIT was caught.
  Expected hashes: `A969AB92 6F58B5B4` (default) and `27C8849E BFAB6F41`
  (`CPUTEST 3000`). `tests/RUNTEST.BAT` runs the test the way the kit does.
- `tests/check_3dsx.py` re-runs the relocation pass of Luma3DS's loader on
  a .3dsx and reports words it would refuse. Kits 1-3's ARM JIT build had 23
  and crashed in the "loader" process on a real 3DS. It also fails a build
  that uses svc 0x91/0x93.
- `tests/launcher/` checks the launcher's listing, disk geometry, new disks,
  CD boot extraction and DOSBox commands against real images. A harness runs
  the bottom-screen UI with scripted buttons. See its README.

## Status

On a real New 3DS XL:
- Kit 3's ARM JIT build didn't start (Luma3DS loader exception,
  R0 = D96077FA). Fixed in kit 4.
- Kit 4's ARM JIT build started and showed the launcher, but crashed the
  kernel (data abort on core 1 or 2, PC FFF2B3F8, FAR = the new JIT block)
  as soon as DOSBox ran x86 code. Versions 2 and 3 both had this. Fixed in
  kit 5 by doing the range flush on the current core.

The new flush can't be tested off-hardware (qemu-arm runs Linux's cache
flush instead). Everything else is tested on a PC so far. Waiting on
results from the 3DS.
