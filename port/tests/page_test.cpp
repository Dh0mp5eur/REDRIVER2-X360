/* Usage: page-test CARCONT.RAW TANCONT.RAW OUT.ppm [control=name...]. The options' two controller pages
 * (port/pad/page.cpp), one above the other, for the layout of data/config.ini changed by these, such as
 * cross=a. Prints their sum, which must be the same as x86 and PowerPC. See pages.sh. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../pad/page.h"
#include "../pad/pad.h"
#include "PsyX/PsyX_public.h"
#include "PsyX/PsyX_globals.h"

PsyXControllerMapping g_gcGameMappings, g_gcMenuMappings;

int main(int argc, char** argv)
{
	if (argc < 4) return 2;
	static unsigned char files[2][PAGE_SIZE], out[PAGE_SIZE];
	for (int i = 0; i < 2; i++)
	{
		FILE* f = fopen(argv[1 + i], "rb");
		if (!f || fread(files[i], 1, PAGE_SIZE, f) != PAGE_SIZE) { printf("can't read %s\n", argv[1 + i]); return 1; }
		fclose(f);
	}
	g_gcGameMappings = g_gcMenuMappings = g_cfg_controllerMapping;
	PsyXControllerMapping& m = g_gcGameMappings;
	struct { const char* name; int* map; const char* control; } uses[] = {
		{ "cross", &m.gc_cross, "righttrigger" }, { "square", &m.gc_square, "lefttrigger" }, { "circle", &m.gc_circle, "b" },
		{ "triangle", &m.gc_triangle, "a" }, { "l1", &m.gc_l1, "leftshoulder" }, { "r1", &m.gc_r1, "rightshoulder" },
		{ "l2", &m.gc_l2, "-rightx" }, { "r2", &m.gc_r2, "rightx" }, { "l3", &m.gc_l3, "x+righty" }, { "r3", &m.gc_r3, "y" },
		{ "select", &m.gc_select, "back" }, { "start", &m.gc_start, "start" }, { "left", &m.gc_dpad_left, "dpleft" },
		{ "axis_left_x", &m.gc_axis_left_x, "leftx" }, { "menu_cross", &g_gcMenuMappings.gc_cross, "a" },
		{ "menu_triangle", &g_gcMenuMappings.gc_triangle, "b" } };
	for (auto& u : uses)
	{
		for (int a = 4; a < argc; a++)
			if (!strncmp(argv[a], u.name, strlen(u.name)) && argv[a][strlen(u.name)] == '=') u.control = argv[a] + strlen(u.name) + 1;
		*u.map = PsyX_LookupGameControllerMapping(u.control, -1);
	}
	FILE* ppm = fopen(argv[3], "wb");
	if (!ppm) return 1;
	fprintf(ppm, "P6\n640 1024\n255\n");
	unsigned sum = 0;
	for (int page = 0; page < 2; page++)
	{
		if (!Page_Make(page, files[0], files[1], out)) { printf("unknown pictures\n"); return 1; }
		for (int i = 0; i < PAGE_SIZE; i++) sum = sum * 31 + out[i];
		for (int y = 0; y < 512; y++)
			for (int x = 0; x < 640; x++)
			{
				const int byte = out[(y / 256 * 3 + x / 256) * 0x8000 + y % 256 * 128 + x % 256 / 2], c = x & 1 ? byte >> 4 : byte & 15;
				const int v = out[11 * 0x8000 + c * 2] | out[11 * 0x8000 + c * 2 + 1] << 8;
				fputc((v & 31) * 255 / 31, ppm); fputc((v >> 5 & 31) * 255 / 31, ppm); fputc((v >> 10 & 31) * 255 / 31, ppm);
			}
	}
	fclose(ppm);
	printf("%08x\n", sum);
	return 0;
}
