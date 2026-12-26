/* The first start: the player's two .bin beside default.xex become the game's
 * files (port/prepare), behind a screen of the SDK's text with a progress bar,
 * then the game starts anew. The screen has the GPU before the game's renderer
 * takes it. Screen and new start from ctr360's native_xsdk_disc_cook.c (GPL-3.0). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <xsdk/gpu.h>
#include <xsdk/log.h>
#include <xsdk/present.h>
#include <xsdk/system.h>
#include <xsdk/text.h>
#include <xsdk/thread.h>
#include <xsdk/xam.h>
#include <time.h>

#include "../prepare/prepare.h"

void Xenon_InstallFaultHandler();	/* system_xenon.cpp */

#define NOTE "driver2-prepare: "	/* launch data of the new start, whose log tells the rest */
#define FULL_BLOCK "\xe2\x96\x88"
#define LIGHT_SHADE "\xe2\x96\x91"
#define FOUR_BLOCKS FULL_BLOCK FULL_BLOCK FULL_BLOCK FULL_BLOCK
enum { MARGIN = 80, BAR_CELLS = 40, LINE_GAP = 8, FRAME_MS = 200, BEGIN_TIMEOUT_MS = 5000 };
static const uint32_t WHITE = 0xFFFFFFFF, GREY = 0xFFA0A0A0, ORANGE = 0xFFF0A020, BLACK = 0xFF000000;

static uint32_t s_width, s_height, s_scale;
static bool s_open;
static uint32_t s_start, s_last;

static uint32_t milliseconds()
{
	timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return now.tv_sec * 1000u + now.tv_nsec / 1000000;
}

static bool open_screen()
{
	if (!NT_SUCCESS(xsdk_gpu_open())) return false;
	if (!NT_SUCCESS(xsdk_present_open(XSDK_DISPLAY_720P, 2, 1, &s_width, &s_height))) { xsdk_gpu_close(); return false; }
	if (!NT_SUCCESS(xsdk_text_open())) { xsdk_present_close(); xsdk_gpu_close(); return false; }
	s_scale = s_width >= 1280 ? 2 : 1;	/* an interlaced output gets 640x480 */
	return s_open = true;
}

static void close_screen()
{
	if (!s_open) return;
	xsdk_text_close();
	xsdk_present_close();
	xsdk_gpu_close();
	s_open = false;
}

/* UTF-8 text wrapped at spaces to the screen's width; returns the y below it. */
static int paragraph(int y, uint32_t scale, uint32_t argb, const char* text)
{
	const int columns = (s_width - 2 * MARGIN) / (XSDK_TEXT_CELL_WIDTH * scale);
	char line[400];
	while (*text)
	{
		int take = 0, space = 0, cells = 0;
		while (text[take] && text[take] != '\n' && take < (int)sizeof(line) - 5)
		{
			if (text[take] == ' ') space = take;
			if (cells == columns) { if (space) take = space; break; }
			for (take++; (text[take] & 0xC0) == 0x80; take++) {}
			cells++;
		}
		memcpy(line, text, take);
		line[take] = 0;
		xsdk_text_draw(MARGIN, y, scale, argb, line);
		y += XSDK_TEXT_CELL_HEIGHT * scale + LINE_GAP;
		text += take;
		while (*text == ' ' || *text == '\n') text++;
	}
	return y;
}

/* A title, a paragraph, then a bar (percent, or -1 for none) and a line under it. */
static void frame(const Prepare& p, int percent, const char* footer)
{
	uint32_t address;
	if (!s_open || !NT_SUCCESS(xsdk_present_begin(&address, BEGIN_TIMEOUT_MS))) return;
	xsdk_gpu_set_target(s_width, s_height);
	/* Black under the text: eDRAM holds anything until the first resolve clears it. */
	for (int y = 0; y < (int)s_height; y += XSDK_TEXT_CELL_HEIGHT * 8)
		xsdk_text_draw(0, y, 8, BLACK, FOUR_BLOCKS FOUR_BLOCKS FOUR_BLOCKS FOUR_BLOCKS);
	int y = s_height / 8;
	y = paragraph(y, s_scale + 1, WHITE, p.title.c_str()) + LINE_GAP * 2;
	y = paragraph(y, s_scale, GREY, p.body.c_str()) + LINE_GAP * 2;
	if (percent >= 0)
	{
		std::string bar;
		for (int i = 0; i < BAR_CELLS; i++) bar += i < percent * BAR_CELLS / 100 ? FULL_BLOCK : LIGHT_SHADE;
		xsdk_text_draw(MARGIN, y, s_scale, ORANGE, bar.c_str());
		y += XSDK_TEXT_CELL_HEIGHT * s_scale + LINE_GAP * 2;
	}
	paragraph(y, s_scale, WHITE, footer);
	xsdk_gpu_resolve(address, s_width, s_height, BLACK);
	xsdk_present_end();
}

static void on_progress(const Prepare& p, unsigned done, unsigned total)
{
	const uint32_t now = milliseconds();
	if (!s_start) { s_start = now ? now : 1; open_screen(); }
	else if (done != total && now - s_last < FRAME_MS) return;
	s_last = now;
	const int percent = total ? (int)((uint64_t)done * 100 / total) : 100;
	char footer[120];
	int n = snprintf(footer, sizeof(footer), "%d %%", percent);
	if (done == total) snprintf(footer + n, sizeof(footer) - n, p.french ? ", le jeu va démarrer" : ", the game is about to start");
	else if (percent >= 5)
	{
		const unsigned minutes = (unsigned)((uint64_t)(now - s_start) * (total - done) / done / 60000) + 1;
		snprintf(footer + n, sizeof(footer) - n, p.french ? ", encore %u minute%s environ" : ", about %u minute%s left", minutes, minutes > 1 ? "s" : "");
	}
	frame(p, percent, footer);
}

static void on_log(const char* text) { xsdk_log_write("%s", text); }

/* Before anything else of the game. Returns when its files are there. */
extern "C" void Xenon_PrepareFiles()
{
	char note[XSDK_LAUNCH_DATA_MAX_BYTES + 1];
	Xenon_InstallFaultHandler();
	note[xsdk_launch_data(note, sizeof(note) - 1)] = 0;
	if (!strncmp(note, NOTE, strlen(NOTE))) xsdk_log_write("[prepare] the previous start made the game's files: %s", note + strlen(NOTE));

	Prepare p;
	p.root = "game:/";
	p.french = xsdk_system_language() == XSDK_LANGUAGE_FRENCH;
	p.progress = on_progress;
	p.log = on_log;
	const PrepareResult result = Prepare_Run(p);
	if (result == PREPARE_READY) return;
	if (result == PREPARE_FAILED)
	{
		if (!s_open && !open_screen()) { xsdk_log_write("[prepare] no screen for the message"); exit(1); }
		/* Until a button is pressed, none being held from the dashboard. */
		for (bool released = false;;)
		{
			unsigned buttons = 0;
			for (int user = 0; user < 4; user++)
			{
				INPUT_STATE state;
				if (XamInputGetState(user, 0, &state) == ERROR_SUCCESS) buttons |= state.gamepad.buttons;
			}
			if (!buttons) released = true;
			else if (released) break;
			frame(p, -1, p.french ? "Appuyez sur un bouton pour quitter." : "Press any button to exit.");
		}
		close_screen();
		exit(1);
	}
	snprintf(note, sizeof(note), NOTE "%s in %u s", p.summary.c_str(), (unsigned)((milliseconds() - s_start) / 1000));
	xsdk_log_write("[prepare] %s", note + strlen(NOTE));
	close_screen();
	/* As the player's own start would be: the renderer takes the GPU without a screen before it. */
	const char* name = ExLoadedImageName ? strrchr(ExLoadedImageName, '\\') : 0;
	char self[300];
	snprintf(self, sizeof(self), "game:/%s", name ? name + 1 : "default.xex");
	xsdk_launch(self, note, strlen(note) + 1);
	xsdk_log_write("[prepare] %s couldn't start again; going on without that", self);
}
