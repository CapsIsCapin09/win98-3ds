WIN98-3DS  -  TEST KIT 1
========================

Three versions of the 3DS DOSBox port (MrHuu's dosbox-3ds) and a test program.
The goal of this round: measure how much faster versions 2 and 3 are than the
original, and check that they run correctly on a real New 3DS.

WHAT'S IN HERE
  3ds/dosbox-3ds-original.3dsx   "DOSBox 1 original"   the existing port, rebuilt unchanged
  3ds/dosbox-3ds-fastflush.3dsx  "DOSBox 2 fast flush" after compiling x86 code, only that code
                                                        is flushed from the CPU cache, not the
                                                        whole cache
  3ds/dosbox-3ds-armjit.3dsx     "DOSBox 3 ARM JIT"    fast flush + full ARM instructions in
                                                        the JIT instead of the smaller Thumb set
  CPUTEST.COM                    runs thousands of x86 instructions, prints a check number
                                 ("hash") and how long it took

YOU NEED
  - Luma3DS + Homebrew Launcher
  - sdmc:/3ds/dspfirm.cdc  (made by the "DSP1" homebrew app; you have it if
    DOSBox for 3DS already has sound/works for you)
  All three versions share the same settings file: sdmc:/3ds/DOSBox/dosbox-SVN.conf

STEPS
  1. Copy the three .3dsx files into sdmc:/3ds/
     Copy CPUTEST.COM into the folder you use as DOSBox's C: drive.

  2. Start "DOSBox 1 original" from the Homebrew Launcher. At the prompt type:
        config -set "cpu core=dynamic"
        config -set "cpu cycles=max"
     then go to your C: drive as usual (for example: mount c ... / c:).
     (Or put core=dynamic and cycles=max under [cpu] in dosbox-SVN.conf.)

  3. Type:  CPUTEST
     The first line MUST be:   CPUTEST hash A969AB92 6F58B5B4

  4. Type:  CPUTEST 3000     -- then run it a second time.
     The hash MUST be:         27C8849E BFAB6F41
     Write down "ticks" and "seconds" from the SECOND run
     (DOSBox speeds itself up during the first few seconds).
     Lower = faster. 18 ticks = 1 second.

  5. Quit DOSBox, then repeat steps 2-4 with "DOSBox 2 fast flush" and
     "DOSBox 3 ARM JIT".

  6. Optional, the real test: boot Windows 98 in each version the way you
     normally do and time it to the desktop with a stopwatch.

IF SOMETHING GOES WRONG
  A different hash, a crash, or a freeze is useful information. Write down
  which version and what happened, and keep using "DOSBox 1 original".
  Versions 2 and 3 have only been tested in an emulator on a PC, not on a
  real 3DS yet.

RESULTS (fill in and send back)
                         CPUTEST hash OK?   CPUTEST 3000 ticks / seconds   Win98 boot time
  DOSBox 1 original      ______             ______ / ______                ______
  DOSBox 2 fast flush    ______             ______ / ______                ______
  DOSBox 3 ARM JIT       ______             ______ / ______                ______
