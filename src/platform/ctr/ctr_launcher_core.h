// Disk image launcher: the parts that do not touch the 3DS screen or buttons.
// Kept free of 3DS headers so it can be tested on a PC (see tests/launcher).
#ifndef __CTR_LAUNCHER_CORE_H__
#define __CTR_LAUNCHER_CORE_H__

#include <stdint.h>
#include <string>
#include <vector>

enum LauncherKind {
	LK_PARENT,  // ".." entry
	LK_DIR,     // folder
	LK_CD,      // .iso / .cue  -> CD-ROM drive
	LK_HDD,     // .img / .vhd bigger than a floppy -> hard disk
	LK_FLOPPY,  // .img / .ima / .flp / .vfd up to 2.88 MB -> floppy
	LK_PROGRAM  // .com / .exe / .bat -> run it, with its folder as C:
};

struct LauncherEntry {
	std::string name;
	LauncherKind kind;
	uint64_t size;
};

struct LauncherGeometry {
	unsigned sectors;    // sectors per track
	unsigned heads;
	unsigned cylinders;
};

bool        launcher_is_root(const std::string& dir);
std::string launcher_parent(const std::string& dir);
std::string launcher_join(const std::string& dir, const std::string& name);
std::string launcher_basename(const std::string& path);

// Folders and disk/CD images in dir: ".." first (unless dir is a root), then
// folders, then images, each group sorted without regard to case.
bool launcher_list(const std::string& dir, std::vector<LauncherEntry>& out);

// The -size geometry DOSBox needs for a hard disk image, taken from the
// partition table (falls back to 63 sectors x 16 heads, DOSBox's own guess).
bool launcher_hdd_geometry(const std::string& path, LauncherGeometry& g, std::string& error);

// DOSBox commands that boot a hard disk or floppy image. When booting a
// floppy, attach_hdd (if not empty) is attached as the first hard disk (C:).
bool launcher_cmds_boot(const std::string& path, LauncherKind kind, const std::string& attach_hdd,
                        std::vector<std::string>& cmds, std::string& error);

// DOSBox commands that mount a program's folder as C: (and cd as D:, if not
// empty) and, when run is set, start the program.
bool launcher_cmds_run(const std::string& path, const std::string& cd, bool run,
                       std::vector<std::string>& cmds, std::string& error);

// New hard disk images: an MBR, one empty FAT16 partition, 63 sectors x
// 520 cylinders, with the heads picked for the size.
int         launcher_newdisk_count();
const char* launcher_newdisk_label(int size);
bool        launcher_make_hdd(const std::string& path, int size, std::string& error);

// dir/base.ext, or dir/base 2.ext, dir/base 3.ext ... whichever doesn't exist yet.
std::string launcher_unique_path(const std::string& dir, const std::string& base, const std::string& ext);

// Copies the floppy image a bootable CD image (El Torito) starts from to out.
bool launcher_extract_cdboot(const std::string& iso, const std::string& out, std::string& error);

// DOSBox commands that open a DOS prompt with a disk image (C: or A:) and/or
// a CD image (D:). Either path may be empty. The prompt starts on the CD when
// start_on_cd is set, otherwise on the disk.
bool launcher_cmds_dos(const std::string& disk, LauncherKind disk_kind, const std::string& cd,
                       bool start_on_cd, std::vector<std::string>& cmds, std::string& error);

#endif
