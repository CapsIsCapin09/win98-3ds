// Disk image launcher: a file browser on the bottom screen that boots a hard
// disk or floppy image, or opens a DOS prompt with a CD image on D:.
#include <3ds.h>
#include <dirent.h>
#include <sys/stat.h>
#include <stdio.h>
#include <string.h>

#include "ctr_gfx.h"
#include "ctr_launcher.h"
#include "ctr_launcher_core.h"

static const char* LAST_DIR_FILE = "sdmc:/3ds/DOSBox/launcher.txt";
static const char* CDBOOT_DIR    = "sdmc:/3ds/DOSBox";
static const char* CDBOOT_FILE   = "sdmc:/3ds/DOSBox/cdboot.ima";  // floppy image taken from a bootable CD

static const int ROW_PITCH = 11;   // pixels per text row
static const int LIST_TOP  = 1;    // first list row
static const int LIST_ROWS = 14;   // rows 1-14
static const int TEXT_X    = 4;
static const int SCREEN_W  = 320;

static const u16 COLOR_BG      = 0x0000;
static const u16 COLOR_BAR     = 0x4A4A;  // dark gray (same value in either byte order)
static const u16 COLOR_LINE    = 0x2929;

// --- drawing -----------------------------------------------------------------

// Bottom of a text row, counted from the bottom of the screen (as the font code does).
static int row_y(int row) { return 228 - ROW_PITCH * row; }

static u16* framebuffer(u16& w, u16& h) {
	return (u16*)gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, &w, &h);  // w = 240, h = 320
}

// x0..x1 from the left, y0..y1 from the bottom, all inclusive
static void fill_rect(int x0, int x1, int y0, int y1, u16 color) {
	u16 w, h;
	u16* fb = framebuffer(w, h);
	if (x0 < 0) x0 = 0;
	if (x1 > h - 1) x1 = h - 1;
	if (y0 < 0) y0 = 0;
	if (y1 > w - 1) y1 = w - 1;
	for (int x = x0; x <= x1; x++)
		for (int y = y0; y <= y1; y++) fb[x * w + y] = color;
}

static void clear_screen() { fill_rect(0, SCREEN_W - 1, 0, 239, COLOR_BG); }

static void bar(int row, u16 color) { fill_rect(0, SCREEN_W - 1, row_y(row), row_y(row) + ROW_PITCH - 1, color); }

static void hline(int row, int x1) {
	int y = row_y(row) + ROW_PITCH / 2;
	fill_rect(0, x1, y, y, COLOR_LINE);
}

// The font only has printable ASCII.
static std::string ascii(const std::string& s) {
	std::string r(s);
	for (size_t i = 0; i < r.size(); i++)
		if ((unsigned char)r[i] < 32 || (unsigned char)r[i] > 126) r[i] = '?';
	return r;
}

// The font's space is only 2 pixels wide: draw each one as two.
static std::string widen(const std::string& s) {
	std::string r;
	for (size_t i = 0; i < s.size(); i++) {
		r += s[i];
		if (s[i] == ' ') r += ' ';
	}
	return r;
}

static int text_width(const std::string& s) {
	return getStringLength(NULL, (char*)widen(s).c_str());
}

// Shortens s to max_w pixels, cutting the end (or the start, for paths).
static std::string fit(const std::string& text, int max_w, bool keep_end = false) {
	std::string s = ascii(text);
	if (text_width(s) <= max_w) return s;
	const std::string dots = "...";
	while (!s.empty() && text_width(s) + text_width(dots) > max_w)
		s.erase(keep_end ? s.begin() : s.end() - 1);
	return keep_end ? dots + s : s + dots;
}

static void text(int row, int x, const std::string& s) {
	std::string w = widen(s);
	gfxDrawText(GFX_BOTTOM, GFX_LEFT, NULL, (char*)w.c_str(), row_y(row), x);
}

static void text_right(int row, const std::string& s) {
	text(row, SCREEN_W - TEXT_X - text_width(s), s);
}

static std::string size_text(uint64_t size) {
	char buf[32];
	if (size >= 1000ULL * 1024 * 1024) snprintf(buf, sizeof(buf), "%.1f GB", size / (1024.0 * 1024 * 1024));
	else if (size >= 1024 * 1024) snprintf(buf, sizeof(buf), "%u MB", (unsigned)(size / (1024 * 1024)));
	else snprintf(buf, sizeof(buf), "%u KB", (unsigned)(size / 1024));
	return buf;
}

static std::string kind_tag(const LauncherEntry& e) {
	switch (e.kind) {
	case LK_CD:     return "CD " + size_text(e.size);
	case LK_HDD:    return "HDD " + size_text(e.size);
	case LK_FLOPPY: return "Floppy";
	case LK_PROGRAM: return "Program";
	default:        return "";
	}
}

// --- saved folder --------------------------------------------------------------

static bool is_dir(const std::string& path) {
	DIR* d = opendir(path.c_str());
	if (!d) return false;
	closedir(d);
	return true;
}

static std::string load_last_dir() {
	FILE* f = fopen(LAST_DIR_FILE, "r");
	if (f) {
		char line[1024];
		if (fgets(line, sizeof(line), f)) {
			line[strcspn(line, "\r\n")] = 0;
			fclose(f);
			if (line[0] && is_dir(line)) return line;
		} else fclose(f);
	}
	if (is_dir("sdmc:/3ds/DOSBox")) return "sdmc:/3ds/DOSBox";
	return "sdmc:/";
}

static void save_last_dir(const std::string& dir) {
	FILE* f = fopen(LAST_DIR_FILE, "w");
	if (!f) return;
	fprintf(f, "%s\n", dir.c_str());
	fclose(f);
}

// --- the browser -------------------------------------------------------------

namespace {

struct Launcher {
	std::string dir;
	std::vector<LauncherEntry> entries;
	int sel, scroll;
	std::string message;            // error or note; cleared on the next key press
	std::string mark_disk, mark_cd; // extra drives picked with X
	LauncherKind mark_disk_kind;
	int newdisk;                    // size picked for a new hard disk, or -1

	Launcher() : sel(0), scroll(0), mark_disk_kind(LK_HDD), newdisk(-1) {}

	// the marked disk, if it is a hard disk (attached when booting a floppy or CD)
	std::string marked_hdd() const { return mark_disk_kind == LK_HDD ? mark_disk : ""; }

	void open(const std::string& d, const std::string& select_name = "") {
		std::vector<LauncherEntry> list;
		if (!launcher_list(d, list)) {
			message = "Can't open " + d;
			return;
		}
		dir = d;
		entries.swap(list);
		sel = scroll = 0;
		for (size_t i = 0; i < entries.size(); i++)
			if (!select_name.empty() && entries[i].name == select_name) sel = (int)i;
		clamp();
	}

	void up() {
		if (launcher_is_root(dir)) return;
		std::string from = launcher_basename(dir);
		open(launcher_parent(dir), from);
	}

	void move(int delta) {
		sel += delta;
		clamp();
	}

	void clamp() {
		int n = (int)entries.size();
		if (sel >= n) sel = n - 1;
		if (sel < 0) sel = 0;
		if (sel < scroll) scroll = sel;
		if (sel >= scroll + LIST_ROWS) scroll = sel - LIST_ROWS + 1;
		if (scroll > n - LIST_ROWS) scroll = n - LIST_ROWS;
		if (scroll < 0) scroll = 0;
	}

	const LauncherEntry* current() const {
		return entries.empty() ? NULL : &entries[sel];
	}

	std::string current_path() const {
		return current() ? launcher_join(dir, current()->name) : "";
	}

	std::string hint() const {
		const LauncherEntry* e = current();
		if (!e) return "This folder has no disk or CD images.";
		switch (e->kind) {
		case LK_PARENT: return "A: go up a folder";
		case LK_DIR:    return "A: open folder";
		case LK_CD:     return marked_hdd().empty() ? "A: DOS prompt, CD on D:   Y: boot the CD"
		                                            : "A: DOS prompt, CD on D:   Y: boot the CD with C:";
		case LK_PROGRAM: return "A: run it (its folder is C:)   Y: DOS prompt there";
		case LK_HDD:    return "A: boot this disk   Y: DOS prompt, disk on C:";
		case LK_FLOPPY: return marked_hdd().empty() ? "A: boot this floppy   Y: DOS prompt on A:"
		                                            : "A: boot this floppy with C:   Y: DOS prompt";
		}
		return "";
	}

	void draw() {
		clear_screen();
		bar(0, COLOR_LINE);
		text(0, TEXT_X, fit(dir, SCREEN_W - 2 * TEXT_X, true));

		for (int r = 0; r < LIST_ROWS; r++) {
			int i = scroll + r;
			if (i >= (int)entries.size()) break;
			const LauncherEntry& e = entries[i];
			int row = LIST_TOP + r;
			if (i == sel) bar(row, COLOR_BAR);

			// marked extra drives show the drive letter they will get
			std::string path = launcher_join(dir, e.name);
			std::string drive;
			if (path == mark_cd) drive = "D:";
			else if (path == mark_disk) drive = (mark_disk_kind == LK_FLOPPY) ? "A:" : "C:";
			std::string tag = kind_tag(e);
			std::string name = e.name;
			if (e.kind == LK_PARENT) name = ".. (up a folder)";
			else if (e.kind == LK_DIR) name += "/";
			int name_x = TEXT_X + 14;
			int tag_w = tag.empty() ? 0 : text_width(tag) + 8;
			if (!drive.empty()) text(row, TEXT_X, drive);
			text(row, name_x, fit(name, SCREEN_W - TEXT_X - name_x - tag_w));
			if (!tag.empty()) text_right(row, tag);
		}
		if (entries.size() > (size_t)LIST_ROWS) {
			char pos[32];
			snprintf(pos, sizeof(pos), "%d/%d", sel + 1, (int)entries.size());
			hline(LIST_TOP + LIST_ROWS, SCREEN_W - 2 * TEXT_X - text_width(pos) - 4);
			text_right(LIST_TOP + LIST_ROWS, pos);
		} else {
			hline(LIST_TOP + LIST_ROWS, SCREEN_W - 1);
		}

		const int full = SCREEN_W - 2 * TEXT_X;
		if (newdisk >= 0) {
			bar(16, COLOR_LINE);
			text(16, TEXT_X, "New hard disk in this folder (FAT16)");
			text(17, TEXT_X, std::string("Size:  < ") + launcher_newdisk_label(newdisk) + " >   Left/Right: change");
			text(18, TEXT_X, fit(message.empty() ? std::string("A: create   B: cancel") : message, full));
		} else {
			std::string disk_drive = (mark_disk_kind == LK_FLOPPY) ? "A:" : "C:";
			text(16, TEXT_X, fit("Marked disk: " + (mark_disk.empty() ? std::string("none") : disk_drive + " " + launcher_basename(mark_disk)), full));
			text(17, TEXT_X, fit("Marked CD: " + (mark_cd.empty() ? std::string("none") : "D: " + launcher_basename(mark_cd)), full));
			text(18, TEXT_X, fit(message.empty() ? hint() : message, full));
		}
		text(19, TEXT_X, fit("X: mark 2nd drive   B: up   SELECT: new hard disk", full));
		text(20, TEXT_X, fit("L/R: page   START: skip launcher (normal DOSBox)", full));

		gfxFlushBuffers();
		gfxScreenSwapBuffers(GFX_BOTTOM, false);
	}

	void toggle_mark() {
		const LauncherEntry* e = current();
		if (!e) return;
		std::string path = current_path();
		if (e->kind == LK_CD) {
			mark_cd = (mark_cd == path) ? "" : path;
		} else if (e->kind == LK_HDD || e->kind == LK_FLOPPY) {
			if (mark_disk == path) mark_disk.clear();
			else { mark_disk = path; mark_disk_kind = e->kind; }
		} else {
			message = "Only disk and CD images can be marked.";
		}
	}

	// A button (or a tap on the highlighted row). Returns true to start DOSBox.
	bool activate(std::vector<std::string>& cmds) {
		const LauncherEntry* e = current();
		if (!e) return false;
		std::string path = current_path();
		std::string error;
		switch (e->kind) {
		case LK_PARENT: up(); return false;
		case LK_DIR:    open(path); return false;
		case LK_CD:
			if (launcher_cmds_dos(mark_disk, mark_disk_kind, path, true, cmds, error)) return true;
			break;
		case LK_HDD:
		case LK_FLOPPY:
			if (launcher_cmds_boot(path, e->kind, marked_hdd(), cmds, error)) return true;
			break;
		case LK_PROGRAM:
			if (launcher_cmds_run(path, mark_cd, true, cmds, error)) return true;
			break;
		}
		message = error;
		return false;
	}

	// Y on a CD image: boot the floppy image inside it, with the marked hard disk as C:.
	bool boot_cd(std::vector<std::string>& cmds) {
		std::string error;
		mkdir(CDBOOT_DIR, 0777);
		if (launcher_extract_cdboot(current_path(), CDBOOT_FILE, error) &&
		    launcher_cmds_boot(CDBOOT_FILE, LK_FLOPPY, marked_hdd(), cmds, error)) return true;
		message = error;
		return false;
	}

	void create_disk() {
		std::string path = launcher_unique_path(dir, "Win98 disk", ".img");
		message = "Creating " + launcher_basename(path) + " ...";
		draw();
		std::string error;
		if (launcher_make_hdd(path, newdisk, error)) {
			newdisk = -1;
			open(dir, launcher_basename(path));
			message = "Created. Y: DOS prompt with it on C:   X: mark it";
		} else {
			message = error;
		}
	}

	// Y button: DOS prompt with the highlighted image plus the marked one.
	bool dos_prompt(std::vector<std::string>& cmds) {
		const LauncherEntry* e = current();
		std::string error;
		std::string disk = mark_disk, cd = mark_cd;
		LauncherKind disk_kind = mark_disk_kind;
		if (e && (e->kind == LK_HDD || e->kind == LK_FLOPPY)) { disk = current_path(); disk_kind = e->kind; }
		else if (e && e->kind == LK_CD) return boot_cd(cmds);
		else if (e && e->kind == LK_PROGRAM) {
			if (launcher_cmds_run(current_path(), mark_cd, false, cmds, error)) return true;
			message = error;
			return false;
		}
		if (disk.empty() && cd.empty()) {
			message = "Pick a disk or CD image first.";
			return false;
		}
		if (launcher_cmds_dos(disk, disk_kind, cd, false, cmds, error)) return true;
		message = error;
		return false;
	}
};

}  // namespace

bool ctr_launcher(std::vector<std::string>& cmds) {
	Launcher l;
	l.open(load_last_dir());
	if (l.dir.empty()) l.open("sdmc:/");
	if (l.dir.empty()) return false;

	hidSetRepeatParameters(24, 4);
	bool redraw = true, start = false;

	while (aptMainLoop()) {
		hidScanInput();
		u32 down = hidKeysDown();
		u32 rep  = hidKeysDownRepeat();

		if (down | (rep & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT | KEY_L | KEY_R))) {
			l.message.clear();
			redraw = true;
		}

		if (l.newdisk >= 0) {  // picking the size of a new hard disk
			int n = launcher_newdisk_count();
			if (rep & KEY_LEFT)  l.newdisk = (l.newdisk + n - 1) % n;
			if (rep & KEY_RIGHT) l.newdisk = (l.newdisk + 1) % n;
			if (down & KEY_B) l.newdisk = -1;
			if (down & KEY_A) l.create_disk();
			if (redraw) { l.draw(); redraw = false; }
			gspWaitForVBlank();
			continue;
		}
		if (down & KEY_SELECT) l.newdisk = 2;  // 1 GB
		if (down & KEY_START) break;
		if (rep & KEY_UP)   l.move(-1);
		if (rep & KEY_DOWN) l.move(1);
		if (rep & (KEY_LEFT | KEY_L))  l.move(-LIST_ROWS);
		if (rep & (KEY_RIGHT | KEY_R)) l.move(LIST_ROWS);
		if (down & KEY_B) l.up();
		if (down & KEY_X) l.toggle_mark();
		if ((down & KEY_A) && l.activate(cmds)) { start = true; break; }
		if ((down & KEY_Y) && l.dos_prompt(cmds)) { start = true; break; }

		if (down & KEY_TOUCH) {
			touchPosition t;
			hidTouchRead(&t);
			int row = (t.py - 1) / ROW_PITCH;  // rows from the top of the screen
			int i = l.scroll + row - LIST_TOP;
			if (row >= LIST_TOP && row < LIST_TOP + LIST_ROWS && i < (int)l.entries.size()) {
				if (i == l.sel) {
					if (l.activate(cmds)) { start = true; break; }
				} else {
					l.sel = i;
					l.clamp();
				}
			}
		}

		if (redraw) {
			l.draw();
			redraw = false;
		}
		gspWaitForVBlank();
	}

	if (start) save_last_dir(l.dir);

	gfxDrawSprite(GFX_BOTTOM, GFX_LEFT, (u8*)ctr_bottom_load_bgr, 240, 320, 0, 0);
	gfxFlushBuffers();
	gfxScreenSwapBuffers(GFX_BOTTOM, false);
	return start;
}
