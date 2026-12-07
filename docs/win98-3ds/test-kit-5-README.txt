WIN98-3DS  -  TEST KIT 5
========================

Three versions of the 3DS DOSBox port (based on MrHuu's dosbox-3ds), for a
New 3DS with Luma3DS and the Homebrew Launcher.

NEW IN KIT 5
  - Versions 2 and 3 no longer crash when DOSBox starts running (for
    example after pressing Y in the launcher). The crash showed "An
    exception occurred", "data abort", with "Arm11 (core 1)" or "core 2".
    Their faster cache flush asked the 3DS to repeat it on its other CPU
    cores, where it pointed at memory that doesn't exist. It now runs only
    on the core DOSBox uses, like version 1's flush does.
  - Version 1 works the same as in kit 4.

NEW IN KIT 4
  - "DOSBox 3 ARM JIT" opens now. In kits 1-3 it crashed right away with
    "An exception occurred" / "Current process: loader". The file had a few
    address values in a form the 3DS's loader can't handle. It was only
    tested on a PC before, and the PC tests couldn't catch this. Every
    build is now checked for it before it goes in a kit.

NEW IN KIT 3
  - The CPU settings are automatic: the fast JIT (core=dynamic) and full
    speed (cycles=max). No more "config -set" typing.
  - The launcher can run DOS programs: highlight a .COM, .EXE or .BAT file
    and press A.
  - The CPU test runs from the launcher (RUNTEST.BAT), no typing needed.

WHAT'S IN HERE
  3ds/dosbox-3ds-original.3dsx   "DOSBox 1 original"   the existing port, unchanged
                                                        except for the launcher
                                                        and CPU settings
  3ds/dosbox-3ds-fastflush.3dsx  "DOSBox 2 fast flush" flushes only newly
                                                        compiled code from the
                                                        CPU cache
  3ds/dosbox-3ds-armjit.3dsx     "DOSBox 3 ARM JIT"    fast flush + full ARM
                                                        instructions in the JIT
  CPUTEST/                       the CPU test (CPUTEST.COM + RUNTEST.BAT)

SETUP
  1. Copy the three .3dsx files into sdmc:/3ds/ (replace the old ones).
     Copy all three, even if you have kit 4.
  2. Copy the CPUTEST folder to the root of the SD card (sdmc:/CPUTEST).
  All three versions share one settings file: sdmc:/3ds/DOSBox/dosbox-SVN.conf

IF A VERSION CRASHES
  If "DOSBox 3 ARM JIT" crashes or freezes, try "DOSBox 2 fast flush", then
  "DOSBox 1 original". Take a photo of any crash screen and tell me what
  you pressed before it.

IF A VERSION CRASHES RIGHT AWAY
  If opening a version still shows "An exception occurred" with
  "Current process: loader", the 3DS couldn't load that .3dsx file. DOSBox
  never started. First check that you copied the kit 5 files (they replace
  the old ones). If it still happens, take a photo of the screen and tell me
  which version, and your Luma3DS version (Rosalina menu: L + D-pad Down +
  SELECT, shown at the top).

CPU TEST (optional, about 2 minutes per version)
  1. Open a version. On the bottom-screen launcher, open the CPUTEST folder,
     highlight RUNTEST.BAT and press A.
  2. It runs the test three times. The hashes must be:
        A969AB92 6F58B5B4   (first run)
        27C8849E BFAB6F41   (second and third runs)
     Write down "ticks" and "seconds" from the LAST run. Lower = faster.
  3. Close DOSBox (HOME, then close) and repeat with the other versions.

LAUNCHER
  It appears on the bottom screen each time DOSBox starts. It shows folders,
  CD images (.iso .cue), disk images (.img .ima .vhd .flp .vfd) and DOS
  programs (.com .exe .bat). Images up to 2.88 MB count as floppies, bigger
  ones as hard disks.

    Up/Down     move (D-pad or Circle Pad)    L/R or Left/Right  page
    A           folder: open it
                hard disk image: boot it (like a PC starting up from it)
                floppy image: boot it
                CD image: DOS prompt with the CD on D:
                program: run it (its folder becomes C:)
    Y           hard disk image: DOS prompt with the disk on C:
                floppy image: DOS prompt with the floppy on A:
                CD image: boot the CD (its startup floppy)
                program: DOS prompt in its folder
    X           mark an image as a second drive, used with the next A or Y:
                  marked CD   -> D: at the DOS prompt
                  marked disk -> C: at the DOS prompt, and attached as C:
                                 when you boot a CD or floppy
    SELECT      make a new, empty hard disk image in this folder
                (256 MB, 512 MB, 1 GB or 2 GB; Left/Right to pick, A to make)
    B           go up a folder
    START       skip the launcher (normal DOSBox)
    Touch       tap an entry to highlight it, tap again to open it

  Programs need a DOS-style name: 8 characters or fewer, like GAME.EXE.

ON-SCREEN KEYBOARD
  Hold the middle button at the bottom edge of the touch screen for half a
  second to open the menu bar, then tap the leftmost button for the
  keyboard. Use its symbols page for \ : and *.

INSTALL WINDOWS 98 FROM YOUR ISO (no PC tools needed)
  Setup is slow on a 3DS, so keep it plugged in. Use "DOSBox 3 ARM JIT". If
  it crashes, freezes or setup shows odd errors, start over with
  "DOSBox 1 original".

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

  Every step was tested with test images, but not with real Windows 98
  media. If a step goes differently from what's written here, tell me what
  you saw.

GOOD TO KNOW
  - The folder you last started from is remembered.
  - When you start something from the launcher, the [autoexec] section of
    dosbox-SVN.conf is skipped. Your other settings apply.
  - CPU settings: if dosbox-SVN.conf says core=auto or cycles=auto (the old
    defaults), they are treated as dynamic and max. Any other value you set
    there (for example cycles=fixed 3000 for an old game) is used as is.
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

PLEASE TELL ME
  - Which versions open, and which crash (and how).
  - CPU test results, if you ran it:
                           hashes OK?   ticks / seconds (last run)
      DOSBox 1 original    ______       ______ / ______
      DOSBox 2 fast flush  ______       ______ / ______
      DOSBox 3 ARM JIT     ______       ______ / ______
  - How far the Windows 98 install got.
