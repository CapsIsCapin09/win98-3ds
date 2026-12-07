// Runs the 3DS launcher UI (ctr_launcher.cpp) on a PC. Buttons come from a
// script, one line per frame (e.g. "DOWN", "A", "TOUCH 40 60", "-"), and each
// screen update is saved as frame_NNN.ppm. Run it in a folder that holds a
// directory named "sdmc:" standing in for the SD card.
//   ui_harness SCRIPT OUTDIR
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "3ds.h"
#include "ctr_launcher.h"

extern const uint8_t ctr_bottom_load_bgr[240 * 320 * 2] = {0};

static u16 fb[240 * 320];
static std::vector<std::string> script;
static size_t frame_no = 0, line_no = 0;
static u32 down = 0;
static touchPosition touch;
static std::string outdir;

u8* gfxGetFramebuffer(gfxScreen_t, gfx3dSide_t, u16* w, u16* h) { *w = 240; *h = 320; return (u8*)fb; }
void gfxFlushBuffers(void) {}
void gspWaitForVBlank(void) {}
void hidSetRepeatParameters(u32, u32) {}
u32 hidKeysDown(void) { return down; }
u32 hidKeysHeld(void) { return down; }
u32 hidKeysDownRepeat(void) { return down; }
void hidTouchRead(touchPosition* p) { *p = touch; }
bool aptMainLoop(void) { return line_no < script.size(); }

void gfxScreenSwapBuffers(gfxScreen_t, bool) {
	char name[512];
	snprintf(name, sizeof(name), "%s/frame_%03zu.ppm", outdir.c_str(), frame_no++);
	FILE* f = fopen(name, "wb");
	fprintf(f, "P6 320 240 255\n");
	for (int sy = 0; sy < 240; sy++)
		for (int sx = 0; sx < 320; sx++) {
			u16 v = fb[sx * 240 + (239 - sy)];  // column-major, bottom-up, as on the 3DS
			unsigned char rgb[3] = { (unsigned char)(((v >> 11) & 31) * 255 / 31),
			                         (unsigned char)(((v >> 5) & 63) * 255 / 63),
			                         (unsigned char)((v & 31) * 255 / 31) };
			fwrite(rgb, 1, 3, f);
		}
	fclose(f);
	printf("frame %zu after line %zu\n", frame_no - 1, line_no);
}

void hidScanInput(void) {
	down = 0;
	if (line_no >= script.size()) return;
	const std::string& l = script[line_no++];
	static const struct { const char* name; u32 key; } keys[] = {
		{"A", KEY_A}, {"B", KEY_B}, {"X", KEY_X}, {"Y", KEY_Y}, {"L", KEY_L}, {"R", KEY_R},
		{"START", KEY_START}, {"SELECT", KEY_SELECT}, {"UP", KEY_DUP}, {"DOWN", KEY_DDOWN}, {"LEFT", KEY_DLEFT}, {"RIGHT", KEY_DRIGHT},
	};
	unsigned x, y;
	if (sscanf(l.c_str(), "TOUCH %u %u", &x, &y) == 2) { down = KEY_TOUCH; touch.px = x; touch.py = y; return; }
	for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++)
		if (l == keys[i].name) down = keys[i].key;
}

int main(int argc, char** argv) {
	if (argc < 3) { fprintf(stderr, "usage: ui_harness SCRIPT OUTDIR\n"); return 2; }
	outdir = argv[2];
	FILE* f = fopen(argv[1], "r");
	char line[256];
	while (f && fgets(line, sizeof(line), f)) {
		line[strcspn(line, "\r\n")] = 0;
		script.push_back(line);
	}
	if (f) fclose(f);
	std::vector<std::string> cmds;
	bool start = ctr_launcher(cmds);
	printf("result: %s\n", start ? "start" : "skip");
	for (size_t i = 0; i < cmds.size(); i++) printf("cmd: %s\n", cmds[i].c_str());
	return 0;
}
