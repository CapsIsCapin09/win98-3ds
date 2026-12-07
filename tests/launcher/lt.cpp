// Host test driver for ctr_launcher_core: prints listings, geometry and the
// DOSBox commands the 3DS launcher would run (one per line).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ctr_launcher_core.h"

static const char* kind_name(LauncherKind k) {
	switch (k) {
	case LK_PARENT: return "PARENT"; case LK_DIR: return "DIR"; case LK_CD: return "CD";
	case LK_HDD: return "HDD"; case LK_FLOPPY: return "FLOPPY"; case LK_PROGRAM: return "PROGRAM";
	}
	return "?";
}

static LauncherKind kind_of(const char* s) {
	if (!strcmp(s, "HDD")) return LK_HDD;
	if (!strcmp(s, "FLOPPY")) return LK_FLOPPY;
	if (!strcmp(s, "CD")) return LK_CD;
	return LK_DIR;
}

static int print(bool ok, const std::vector<std::string>& cmds, const std::string& error) {
	if (!ok) { printf("ERROR: %s\n", error.c_str()); return 1; }
	for (size_t i = 0; i < cmds.size(); i++) printf("%s\n", cmds[i].c_str());
	return 0;
}

int main(int argc, char** argv) {
	if (argc < 3) { fprintf(stderr, "usage: lt list|geom|parent|boot|dos|make|unique|cdboot ...\n"); return 2; }
	std::string op = argv[1];
	std::vector<std::string> cmds;
	std::string error;
	if (op == "list") {
		std::vector<LauncherEntry> e;
		if (!launcher_list(argv[2], e)) { printf("ERROR: can't list\n"); return 1; }
		for (size_t i = 0; i < e.size(); i++)
			printf("%-6s %12llu %s\n", kind_name(e[i].kind), (unsigned long long)e[i].size, e[i].name.c_str());
		return 0;
	}
	if (op == "parent") { printf("%s\n", launcher_parent(argv[2]).c_str()); return 0; }
	if (op == "geom") {
		LauncherGeometry g;
		if (!launcher_hdd_geometry(argv[2], g, error)) { printf("ERROR: %s\n", error.c_str()); return 1; }
		printf("%u %u %u\n", g.sectors, g.heads, g.cylinders);
		return 0;
	}
	if (op == "boot" && argc >= 4)
		return print(launcher_cmds_boot(argv[2], kind_of(argv[3]), argc >= 5 ? argv[4] : "", cmds, error), cmds, error);
	if (op == "run" && argc >= 5)  // run PATH CD RUN(0/1)
		return print(launcher_cmds_run(argv[2], argv[3], atoi(argv[4]) != 0, cmds, error), cmds, error);
	if (op == "make" && argc >= 4) {  // make PATH SIZE (0-3)
		if (!launcher_make_hdd(argv[2], atoi(argv[3]), error)) { printf("ERROR: %s\n", error.c_str()); return 1; }
		printf("made %s (%s)\n", argv[2], launcher_newdisk_label(atoi(argv[3])));
		return 0;
	}
	if (op == "unique" && argc >= 5) { printf("%s\n", launcher_unique_path(argv[2], argv[3], argv[4]).c_str()); return 0; }
	if (op == "cdboot" && argc >= 4) {  // cdboot ISO OUT
		if (!launcher_extract_cdboot(argv[2], argv[3], error)) { printf("ERROR: %s\n", error.c_str()); return 1; }
		printf("extracted\n");
		return 0;
	}
	if (op == "dos" && argc >= 6)
		return print(launcher_cmds_dos(argv[2], kind_of(argv[3]), argv[4], atoi(argv[5]) != 0, cmds, error), cmds, error);
	fprintf(stderr, "bad arguments\n");
	return 2;
}
