# Launcher tests (run on a Linux PC)

`lt` checks the launcher's folder listing, disk geometry and the DOSBox
commands it makes; `ui_harness` runs the real bottom-screen UI code with a
button script and saves every screen update as an image.

```sh
C=src/platform/ctr
g++ -O1 -I$C -o lt tests/launcher/lt.cpp $C/ctr_launcher_core.cpp
nasm -f bin -DDRIVE=0x80 -o bootmark_hdd.bin tests/launcher/bootmark.asm
nasm -f bin -DDRIVE=0x00 -o bootmark_fdd.bin tests/launcher/bootmark.asm
mkdir -p out/img/"My Images" out/img/Sub
python3 tests/launcher/mkimages.py out bootmark_hdd.bin bootmark_fdd.bin   # needs mkfs.fat, mtools
./lt list out/img
./lt boot out/img/boot255.img HDD        # commands to boot a hard disk image
./lt dos "out/img/My Images/fat16 disk.img" HDD some.iso 0
```

Pass each printed line to a Linux DOSBox build as `-c "<line>"` (with
`-noautoexec`). The boot images write `BOOTOK` and the BIOS geometry to
sector 2 of the image, so a successful boot can be checked afterwards.

UI harness (uses the stand-in `host3ds/3ds.h` instead of libctru):

```sh
for f in text font font2; do gcc -c -w -Itests/launcher/host3ds -I$C -o $f.o $C/$f.c; done
python3 -c "d=open('$C/include/font.bgr','rb').read(); open('font_bgr.c','w').write('#include <stdint.h>\nconst uint8_t font_bgr[]={'+','.join(map(str,d))+'};')"
gcc -c font_bgr.c
g++ -Itests/launcher/host3ds -I$C -o ui_harness tests/launcher/ui_harness.cpp \
    $C/ctr_launcher.cpp $C/ctr_launcher_core.cpp $C/ctr_gfx.cpp text.o font.o font2.o font_bgr.o
mkdir -p "sdmc:/3ds/DOSBox" frames && printf '%s\n' - DOWN A > script.txt
./ui_harness script.txt frames && python3 tests/launcher/ppm2png.py frames/frame_000.ppm f0.png
```
