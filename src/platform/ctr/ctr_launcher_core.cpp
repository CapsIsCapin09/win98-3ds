// Disk image launcher: folder listing, disk geometry and DOSBox commands.
// No 3DS-specific code here, so it also builds and runs on a PC for testing.
#include "ctr_launcher_core.h"
#include "launcher/launcher_boot.h"

#include <algorithm>
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static const uint64_t FLOPPY_MAX = 2949120;  // 2.88 MB

static std::string lower(const std::string& s) {
	std::string r(s);
	for (size_t i = 0; i < r.size(); i++)
		if (r[i] >= 'A' && r[i] <= 'Z') r[i] = r[i] - 'A' + 'a';
	return r;
}

static bool ends_with(const std::string& s, const char* suffix) {
	size_t n = strlen(suffix);
	return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
}

bool launcher_is_root(const std::string& dir) {
	return dir == "/" || ends_with(dir, ":/");
}

std::string launcher_parent(const std::string& dir) {
	if (launcher_is_root(dir)) return dir;
	std::string d(dir);
	while (d.size() > 1 && d[d.size() - 1] == '/') d.erase(d.size() - 1);
	size_t slash = d.rfind('/');
	if (slash == std::string::npos) return dir;
	std::string parent = d.substr(0, slash + 1);  // keep the slash: "sdmc:/" or "/"
	if (!launcher_is_root(parent) && parent.size() > 1) parent.erase(parent.size() - 1);
	return parent;
}

std::string launcher_join(const std::string& dir, const std::string& name) {
	if (!dir.empty() && dir[dir.size() - 1] == '/') return dir + name;
	return dir + "/" + name;
}

std::string launcher_basename(const std::string& path) {
	size_t slash = path.rfind('/');
	return slash == std::string::npos ? path : path.substr(slash + 1);
}

static bool image_kind(const std::string& name, uint64_t size, LauncherKind& kind) {
	std::string n = lower(name);
	if (ends_with(n, ".iso") || ends_with(n, ".cue")) { kind = LK_CD; return true; }
	if (ends_with(n, ".ima") || ends_with(n, ".flp") || ends_with(n, ".vfd")) { kind = LK_FLOPPY; return true; }
	if (ends_with(n, ".com") || ends_with(n, ".exe") || ends_with(n, ".bat")) { kind = LK_PROGRAM; return true; }
	if (ends_with(n, ".img") || ends_with(n, ".vhd")) {
		kind = (size <= FLOPPY_MAX) ? LK_FLOPPY : LK_HDD;
		return true;
	}
	return false;
}

// Case-insensitive, with runs of digits compared as numbers ("Disc 2" < "Disc 10").
static int natural_cmp(const std::string& a, const std::string& b) {
	size_t i = 0, j = 0;
	while (i < a.size() && j < b.size()) {
		if (isdigit((unsigned char)a[i]) && isdigit((unsigned char)b[j])) {
			size_t i0 = i, j0 = j;
			while (i0 < a.size() && a[i0] == '0') i0++;
			while (j0 < b.size() && b[j0] == '0') j0++;
			size_t i1 = i0, j1 = j0;
			while (i1 < a.size() && isdigit((unsigned char)a[i1])) i1++;
			while (j1 < b.size() && isdigit((unsigned char)b[j1])) j1++;
			if (i1 - i0 != j1 - j0) return (i1 - i0 < j1 - j0) ? -1 : 1;
			int c = a.compare(i0, i1 - i0, b, j0, j1 - j0);
			if (c) return c;
			i = i1; j = j1;
			continue;
		}
		int ca = tolower((unsigned char)a[i]), cb = tolower((unsigned char)b[j]);
		if (ca != cb) return ca < cb ? -1 : 1;
		i++; j++;
	}
	if (i < a.size()) return 1;
	if (j < b.size()) return -1;
	return strcasecmp(a.c_str(), b.c_str());
}

static bool entry_less(const LauncherEntry& a, const LauncherEntry& b) {
	int ga = (a.kind == LK_PARENT) ? 0 : (a.kind == LK_DIR) ? 1 : 2;
	int gb = (b.kind == LK_PARENT) ? 0 : (b.kind == LK_DIR) ? 1 : 2;
	if (ga != gb) return ga < gb;
	return natural_cmp(a.name, b.name) < 0;
}

bool launcher_list(const std::string& dir, std::vector<LauncherEntry>& out) {
	out.clear();
	DIR* dp = opendir(dir.c_str());
	if (!dp) return false;
	if (!launcher_is_root(dir)) {
		LauncherEntry up = { "..", LK_PARENT, 0 };
		out.push_back(up);
	}
	struct dirent* de;
	while ((de = readdir(dp)) != NULL) {
		std::string name(de->d_name);
		if (name.empty() || name[0] == '.') continue;  // ".", "..", hidden
		struct stat st;
		if (stat(launcher_join(dir, name).c_str(), &st) != 0) continue;
		LauncherEntry e;
		e.name = name;
		e.size = (uint64_t)st.st_size;
		if (S_ISDIR(st.st_mode)) e.kind = LK_DIR;
		else if (!image_kind(name, e.size, e.kind)) continue;
		out.push_back(e);
	}
	closedir(dp);
	std::sort(out.begin(), out.end(), entry_less);
	return true;
}

bool launcher_hdd_geometry(const std::string& path, LauncherGeometry& g, std::string& error) {
	struct stat st;
	if (stat(path.c_str(), &st) != 0) { error = "Can't open the image file."; return false; }
	uint64_t size = (uint64_t)st.st_size;
	// DOSBox SVN reads disk images with 32-bit file offsets (ftell/fseek)
	if (size >= 0x80000000ULL) {
		error = "Disk images of 2 GB or more don't work in this DOSBox.";
		return false;
	}

	FILE* f = fopen(path.c_str(), "rb");
	if (!f) { error = "Can't open the image file."; return false; }
	unsigned char mbr[512];
	bool ok = fread(mbr, 1, 512, f) == 512;
	// A fixed-size VHD is a raw image with a 512-byte footer at the end.
	unsigned char footer[8];
	bool vhd_footer = false;
	if (ok && size >= 1024 && fseek(f, (long)(size - 512), SEEK_SET) == 0 &&
	    fread(footer, 1, 8, f) == 8 && memcmp(footer, "conectix", 8) == 0)
		vhd_footer = true;
	fclose(f);
	if (!ok) { error = "The image file is too small."; return false; }
	if (memcmp(mbr, "conectix", 8) == 0) {
		error = "Dynamic VHD isn't supported. Use a fixed VHD or a raw .img.";
		return false;
	}
	if (mbr[510] != 0x55 || mbr[511] != 0xAA) {
		error = "Not a bootable hard disk image (no boot signature).";
		return false;
	}
	if (vhd_footer) size -= 512;

	unsigned heads = 0, sectors = 0;
	// 1) partition table: the end of the first used partition gives heads and sectors
	for (int i = 0; i < 4 && !heads; i++) {
		const unsigned char* p = mbr + 0x1BE + 16 * i;
		if (p[4] == 0) continue;           // unused entry
		unsigned h = (unsigned)p[5] + 1;   // end head
		unsigned s = p[6] & 63;            // end sector
		if (s >= 1 && h >= 1 && h <= 255) { heads = h; sectors = s; }
	}
	// 2) no partition table: a FAT boot sector at the start of the disk
	if (!heads) {
		unsigned s = mbr[0x18] | (mbr[0x19] << 8);
		unsigned h = mbr[0x1A] | (mbr[0x1B] << 8);
		if (s >= 1 && s <= 63 && h >= 1 && h <= 255 && mbr[0x0B] == 0x00 && mbr[0x0C] == 0x02) {
			heads = h; sectors = s;
		}
	}
	// 3) DOSBox's default guess
	if (!heads) { heads = 16; sectors = 63; }

	uint64_t cyl = size / ((uint64_t)heads * sectors * 512);
	if (cyl == 0) { error = "The image file is too small for a hard disk."; return false; }
	g.heads = heads;
	g.sectors = sectors;
	g.cylinders = (unsigned)cyl;
	return true;
}

static std::string quoted(const std::string& path) {
	return "\"" + path + "\"";
}

static std::string size_arg(const LauncherGeometry& g) {
	char buf[64];
	snprintf(buf, sizeof(buf), " -size 512,%u,%u,%u", g.sectors, g.heads, g.cylinders);
	return buf;
}

// mount by drive number with no filesystem: works for FAT16, FAT32 or anything else
static bool attach_hdd_cmd(const std::string& path, std::vector<std::string>& cmds, std::string& error) {
	LauncherGeometry g;
	if (!launcher_hdd_geometry(path, g, error)) return false;
	cmds.push_back("imgmount 2 " + quoted(path) + " -t hdd -fs none" + size_arg(g));
	return true;
}

bool launcher_cmds_boot(const std::string& path, LauncherKind kind, const std::string& attach_hdd,
                        std::vector<std::string>& cmds, std::string& error) {
	cmds.clear();
	if (kind == LK_HDD) {
		if (!attach_hdd_cmd(path, cmds, error)) return false;
		cmds.push_back("boot -l c");
		return true;
	}
	if (kind == LK_FLOPPY) {
		if (!attach_hdd.empty() && !attach_hdd_cmd(attach_hdd, cmds, error)) return false;
		cmds.push_back("boot " + quoted(path));
		return true;
	}
	error = "Only disk images can be booted.";
	return false;
}

// A DOS 8.3 name: DOS can't start a program by its long name.
static bool dos_name(const std::string& name) {
	size_t dot = name.rfind('.');
	std::string base = name.substr(0, dot), ext = (dot == std::string::npos) ? "" : name.substr(dot + 1);
	if (base.empty() || base.size() > 8 || ext.size() > 3) return false;
	for (size_t i = 0; i < name.size(); i++) {
		unsigned char c = name[i];
		if (i == dot) continue;
		if (!isalnum(c) && !strchr("!#$%&'()-@^_`{}~", c)) return false;
	}
	return true;
}

bool launcher_cmds_run(const std::string& path, const std::string& cd, bool run,
                       std::vector<std::string>& cmds, std::string& error) {
	cmds.clear();
	std::string name = launcher_basename(path);
	if (run && !dos_name(name)) {
		error = "DOS can't run " + name + ": rename it to 8 letters or fewer, like GAME.EXE.";
		return false;
	}
	std::string dir = path.substr(0, path.size() - name.size());  // keeps the trailing slash
	cmds.push_back("mount c " + quoted(dir));
	if (!cd.empty()) cmds.push_back("imgmount d " + quoted(cd) + " -t iso");
	cmds.push_back("c:");
	if (run) cmds.push_back(name);
	return true;
}

// --- new hard disk images -----------------------------------------------------

static const unsigned NEW_SPT = 63, NEW_CYL = 520;  // 520 cylinders: under the BIOS's 1024
static const struct { const char* label; unsigned heads; } NEW_SIZES[] = {
	{ "256 MB", 16 }, { "512 MB", 32 }, { "1 GB", 64 }, { "2 GB", 128 },  // 2 GB = 2047 MB
};

int launcher_newdisk_count() { return (int)(sizeof(NEW_SIZES) / sizeof(NEW_SIZES[0])); }

const char* launcher_newdisk_label(int size) {
	return (size >= 0 && size < launcher_newdisk_count()) ? NEW_SIZES[size].label : "";
}

static void put16(unsigned char* p, unsigned v) { p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF; }
static void put32(unsigned char* p, uint32_t v) { put16(p, v & 0xFFFF); put16(p + 2, v >> 16); }
static uint32_t get32(const unsigned char* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

static bool exists(const std::string& path) {
	struct stat st;
	return stat(path.c_str(), &st) == 0;
}

std::string launcher_unique_path(const std::string& dir, const std::string& base, const std::string& ext) {
	std::string path = launcher_join(dir, base + ext);
	for (int n = 2; exists(path) && n < 1000; n++) {
		char num[16];
		snprintf(num, sizeof(num), " %d", n);
		path = launcher_join(dir, base + num + ext);
	}
	return path;
}

bool launcher_make_hdd(const std::string& path, int size, std::string& error) {
	if (size < 0 || size >= launcher_newdisk_count()) { error = "Unknown disk size."; return false; }
	if (exists(path)) { error = "A file with that name already exists."; return false; }
	const unsigned heads = NEW_SIZES[size].heads;
	const uint32_t total = NEW_SPT * heads * NEW_CYL;  // sectors
	const uint32_t start = NEW_SPT;                    // partition starts on the second track
	const uint32_t part = total - start;
	const uint32_t reserved = 1, root_entries = 512, root_secs = root_entries * 32 / 512;

	// FAT16: the smallest clusters that keep the count under 65525
	uint32_t spc, fat_secs = 0, clusters = 0;
	for (spc = 2; spc <= 64; spc *= 2) {
		uint32_t t1 = part - (reserved + root_secs), t2 = 256 * spc + 2;
		fat_secs = (t1 + t2 - 1) / t2;
		clusters = (part - reserved - 2 * fat_secs - root_secs) / spc;
		if (clusters <= 65524) break;
	}
	if (spc > 64 || clusters < 4085) { error = "Can't lay out a FAT16 disk of that size."; return false; }

	// everything up to the end of the root folder; the data area can hold anything
	std::vector<unsigned char> img((size_t)(start + reserved + 2 * fat_secs + root_secs) * 512, 0);

	unsigned char* mbr = &img[0];
	memcpy(mbr, launcher_mbr, sizeof(launcher_mbr));
	unsigned char* pe = mbr + 0x1BE;
	const unsigned last_cyl = NEW_CYL - 1;
	pe[0] = 0x80;                                                  // active
	pe[1] = 1; pe[2] = 1; pe[3] = 0;                               // start: head 1, sector 1, cylinder 0
	pe[4] = 0x06;                                                  // FAT16
	pe[5] = heads - 1; pe[6] = ((last_cyl >> 2) & 0xC0) | NEW_SPT; pe[7] = last_cyl & 0xFF;
	put32(pe + 8, start);
	put32(pe + 12, part);
	mbr[510] = 0x55; mbr[511] = 0xAA;

	unsigned char* vbr = &img[start * 512];
	memcpy(vbr, launcher_vbr, sizeof(launcher_vbr));
	memcpy(vbr + 3, "MSWIN4.1", 8);
	put16(vbr + 0x0B, 512);
	vbr[0x0D] = spc;
	put16(vbr + 0x0E, reserved);
	vbr[0x10] = 2;                                                 // FATs
	put16(vbr + 0x11, root_entries);
	put16(vbr + 0x13, 0);                                          // sector count is in 0x20
	vbr[0x15] = 0xF8;                                              // hard disk
	put16(vbr + 0x16, fat_secs);
	put16(vbr + 0x18, NEW_SPT);
	put16(vbr + 0x1A, heads);
	put32(vbr + 0x1C, start);                                      // hidden sectors
	put32(vbr + 0x20, part);
	vbr[0x24] = 0x80;                                              // drive number
	vbr[0x26] = 0x29;                                              // extended boot signature
	put32(vbr + 0x27, (uint32_t)time(NULL));                       // volume serial number
	memcpy(vbr + 0x2B, "NO NAME    ", 11);
	memcpy(vbr + 0x36, "FAT16   ", 8);

	for (int i = 0; i < 2; i++) {
		unsigned char* fat = &img[(start + reserved + i * fat_secs) * 512];
		fat[0] = 0xF8; fat[1] = 0xFF; fat[2] = 0xFF; fat[3] = 0xFF;
	}

	FILE* f = fopen(path.c_str(), "wb");
	if (!f) { error = "Can't create the file (is the SD card full or locked?)."; return false; }
	bool ok = fwrite(&img[0], 1, img.size(), f) == img.size() && fflush(f) == 0;
	// grow the file to its full size without writing the data area
	if (ok && ftruncate(fileno(f), (off_t)total * 512) != 0) {
		static const std::vector<unsigned char> zeros(1024 * 1024, 0);
		uint64_t left = (uint64_t)total * 512 - img.size();
		while (ok && left) {
			size_t n = left < zeros.size() ? (size_t)left : zeros.size();
			ok = fwrite(&zeros[0], 1, n, f) == n;
			left -= n;
		}
	}
	if (fclose(f) != 0) ok = false;
	struct stat st;
	if (!ok || stat(path.c_str(), &st) != 0 || (uint64_t)st.st_size != (uint64_t)total * 512) {
		remove(path.c_str());
		error = "Couldn't write the disk image (is the SD card full?).";
		return false;
	}
	return true;
}

// --- booting a CD image -------------------------------------------------------

bool launcher_extract_cdboot(const std::string& iso, const std::string& out, std::string& error) {
	if (!ends_with(lower(iso), ".iso")) { error = "Only .iso CD images can be booted."; return false; }
	FILE* f = fopen(iso.c_str(), "rb");
	if (!f) { error = "Can't open the CD image."; return false; }
	unsigned char vd[2048], cat[2048];
	bool ok = fseek(f, 17 * 2048, SEEK_SET) == 0 && fread(vd, 1, 2048, f) == 2048 &&
	          vd[0] == 0 && memcmp(vd + 1, "CD001", 5) == 0 &&
	          memcmp(vd + 7, "EL TORITO SPECIFICATION", 23) == 0;
	if (ok) ok = fseek(f, (long)get32(vd + 0x47) * 2048, SEEK_SET) == 0 && fread(cat, 1, 2048, f) == 2048 &&
	             cat[0] == 1 && cat[30] == 0x55 && cat[31] == 0xAA && cat[32] == 0x88;
	if (!ok) { fclose(f); error = "This CD image isn't bootable."; return false; }

	uint32_t size;
	switch (cat[33] & 0x0F) {
	case 1: size = 1228800; break;
	case 2: size = 1474560; break;
	case 3: size = 2949120; break;
	default:
		fclose(f);
		error = "This CD doesn't boot from a floppy image, which is all DOSBox can boot.";
		return false;
	}
	std::vector<unsigned char> img(size);
	ok = fseek(f, (long)get32(cat + 40) * 2048, SEEK_SET) == 0 && fread(&img[0], 1, size, f) == size;
	fclose(f);
	if (!ok) { error = "The CD image is cut short."; return false; }

	FILE* o = fopen(out.c_str(), "wb");
	if (!o) { error = "Can't write " + out; return false; }
	ok = fwrite(&img[0], 1, size, o) == size;
	if (fclose(o) != 0 || !ok) { error = "Can't write " + out; return false; }
	return true;
}

bool launcher_cmds_dos(const std::string& disk, LauncherKind disk_kind, const std::string& cd,
                       bool start_on_cd, std::vector<std::string>& cmds, std::string& error) {
	cmds.clear();
	std::string disk_drive;
	if (!disk.empty()) {
		if (disk_kind == LK_HDD) {
			LauncherGeometry g;
			if (!launcher_hdd_geometry(disk, g, error)) return false;
			// needs a FAT12/FAT16 filesystem: DOSBox can't read FAT32 at the DOS prompt
			cmds.push_back("imgmount c " + quoted(disk) + " -t hdd" + size_arg(g));
			disk_drive = "c:";
		} else if (disk_kind == LK_FLOPPY) {
			cmds.push_back("imgmount a " + quoted(disk) + " -t floppy");
			disk_drive = "a:";
		} else {
			error = "Not a disk image.";
			return false;
		}
	}
	if (!cd.empty()) cmds.push_back("imgmount d " + quoted(cd) + " -t iso");
	if (cmds.empty()) { error = "Nothing selected."; return false; }
	if (!cd.empty() && (start_on_cd || disk_drive.empty())) cmds.push_back("d:");
	else cmds.push_back(disk_drive);
	return true;
}
