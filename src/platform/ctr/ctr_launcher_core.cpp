// Disk image launcher: folder listing, disk geometry and DOSBox commands.
// No 3DS-specific code here, so it also builds and runs on a PC for testing.
#include "ctr_launcher_core.h"

#include <algorithm>
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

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

bool launcher_cmds_boot(const std::string& path, LauncherKind kind,
                        std::vector<std::string>& cmds, std::string& error) {
	cmds.clear();
	if (kind == LK_HDD) {
		LauncherGeometry g;
		if (!launcher_hdd_geometry(path, g, error)) return false;
		// mount by drive number with no filesystem: boots FAT16, FAT32 or anything else
		cmds.push_back("imgmount 2 " + quoted(path) + " -t hdd -fs none" + size_arg(g));
		cmds.push_back("boot -l c");
		return true;
	}
	if (kind == LK_FLOPPY) {
		cmds.push_back("boot " + quoted(path));
		return true;
	}
	error = "Only disk images can be booted. Use Y for a CD image.";
	return false;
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
