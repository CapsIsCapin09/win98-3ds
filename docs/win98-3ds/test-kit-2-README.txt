WIN98-3DS  -  TEST KIT 2
========================

Three versions of the 3DS DOSBox port (MrHuu's dosbox-3ds) and a test program.
The goal of this round: measure how much faster versions 2 and 3 are than the
original, and check that they run correctly on a real New 3DS.

NEW IN KIT 2: a file browser on the bottom screen to start disk and CD images
(see "LAUNCHER" below). All three versions have it. To get the normal DOSBox
prompt instead, press START on the launcher.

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

  2. Start "DOSBox 1 original" from the Homebrew Launcher, press START on the
     bottom-screen launcher to skip it, and at the prompt type:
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


LAUNCHER (the new file browser)
  It appears on the bottom screen each time DOSBox starts. It shows folders,
  CD images (.iso .cue) and disk images (.img .ima .vhd .flp .vfd).
  Images up to 2.88 MB count as floppies, bigger ones as hard disks.

    Up/Down     move (D-pad or Circle Pad)    L/R or Left/Right  page
    A           folder: open it
                hard disk image: boot it (like a PC starting up from it)
                floppy image: boot it
                CD image: DOS prompt with the CD on D:
    Y           hard disk image: DOS prompt with the disk on C:
                floppy image: DOS prompt with the floppy on A:
                CD image: boot the CD (its startup floppy)
    X           mark an image as a second drive, used with the next A or Y:
                  marked CD   -> D: at the DOS prompt
                  marked disk -> C: at the DOS prompt, and attached as C:
                                 when you boot a CD or floppy
    SELECT      make a new, empty hard disk image in this folder
                (256 MB, 512 MB, 1 GB or 2 GB; Left/Right to pick, A to make)
    B           go up a folder
    START       skip the launcher (normal DOSBox)
    Touch       tap an entry to highlight it, tap again to open it

INSTALL WINDOWS 98 FROM YOUR ISO (no PC tools needed)
  Tip: setup is slow on a 3DS. Keep it plugged in. Set core=dynamic and
  cycles=max under [cpu] in sdmc:/3ds/DOSBox/dosbox-SVN.conf first, and use
  "DOSBox 3 ARM JIT" if it passed the CPUTEST check.

  1. Put your Windows 98 .iso in a folder on the SD card and open that
     folder in the launcher.
  2. Make the hard disk: press SELECT, pick 1 GB, press A.
     "Win98 disk.img" appears in the list.
  3. Copy the setup files onto it: highlight the .iso and press X, then
     highlight "Win98 disk.img" and press Y. At the C:\> prompt type:
         md c:\win98
         copy d:\win98\*.* c:\win98
     When it's done, type  exit  and start DOSBox again.
  4. Boot the CD with the disk attached: highlight "Win98 disk.img" and
     press X, then highlight the .iso and press Y.
     In the menus pick "Boot from CD-ROM", then
     "Start computer without CD-ROM support". At the A:\> prompt type:
         c:
         cd \win98
         setup
     (If setup stops at ScanDisk, type  setup /is  instead.)
  5. When setup restarts the computer, DOSBox may stop or freeze. Close it
     (HOME, then close the app) and start it again. Highlight
     "Win98 disk.img" and press A. Setup carries on from the disk.
     From then on, A on "Win98 disk.img" starts Windows 98.

  Why the extra steps: the CD can't be seen once Windows 98 or its startup
  floppy has booted, because this DOSBox has no emulated IDE CD drive. So
  setup runs from the copy on C: (step 3), the way DOSBox users usually do it.

  I tested every step with test images, but not with real Windows 98 media.
  So if a step goes differently from what's written here, tell me what you
  saw.

GOOD TO KNOW
  - The folder you last started from is remembered.
  - When you start from the launcher, the [autoexec] section of
    dosbox-SVN.conf is skipped. Your other settings (cpu, memory, ...) apply.
  - The DOS prompt (Y) can only open FAT16 disks, because DOSBox's own DOS
    can't read FAT32. Booting with A works for FAT16 and FAT32. Disks the
    launcher makes are FAT16.
  - Disk images must be smaller than 2 GB, and .vhd files must be
    "fixed size" (not dynamic). The launcher tells you if not.
  - Booting a CD needs an .iso that boots from a floppy image (Windows 98
    CDs do). The floppy is copied to sdmc:/3ds/DOSBox/cdboot.ima.
  - To turn the launcher off, add this to dosbox-SVN.conf:
        [sdl]
        launcher=false

PLEASE ALSO TELL ME
  - Did the launcher show up and work with the buttons and touch screen?
  - Did SELECT make a disk, and did the Windows 98 steps work?
  - If you already have a Windows 98 disk image: did it boot with A?
