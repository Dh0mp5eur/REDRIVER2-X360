/* The options' controller pages, for an Xbox 360 controller.
 *
 * The discs have them as pictures of a PlayStation pad, texts included: DATA/CARCONT.RAW and TANCONT.RAW,
 * 640x512, 16 colours. The page is made again from the player's own two files: their background, with the texts
 * and the pad wiped out, the controller of page_art.h, and the texts, cut out of the pictures and put where
 * config.ini's [controls_game] has each action. So nothing of the discs is here, and nothing is translated.
 * A picture that isn't in s_versions is shown as it is. Integers only: the same page on every machine. */
#include <stdlib.h>
#include <string.h>
#include "page.h"
#include "pad.h"
#include "page_art.h"
#include "PsyX/PsyX_public.h"
#include "PsyX/PsyX_globals.h"

extern PsyXControllerMapping g_gcGameMappings, g_gcMenuMappings;	/* redriver2_psxpc.cpp */

typedef unsigned char u8;
enum { W = 640, H = 512, TILE = 0x8000, PALETTE = 11 * TILE };
/* page_art.py */
enum { ART_X = 88, ART_Y = 108, ART_W = 476, ART_H = 284, CELL = 29, CELLS = 21 };
enum { BIG = 0, SMALL = 4, BUMPERS = 8, STICKS = 12, DPAD = 14, BACK_START = 15, ARROWS = 17 };
/* The frames of "Press ...", under the controller, and of the looks, on the right: what's in them stays. */
enum { HINTS_Y = 389, LOOKS_X = 419, LOOKS_Y = 349, LOOKS_X1 = 589, LOOKS_Y1 = 450 };

enum { ACCELERATE, BRAKE, BURNOUT, HANDBRAKE, HARD_STEER, HORN, CAR_VIEW, CAR_PAUSE, STEER, ANALOG_STEER,
	RUN, WALK_BACK, ACTION, GET_OUT, TANNER_VIEW, TANNER_PAUSE, DIRECTION, ANALOG_DIRECTION, TEXTS };

struct Rect { short x0, y0, x1, y1; };
struct Version
{
	unsigned hash[2];			/* FNV-1a of CARCONT.RAW, TANCONT.RAW */
	short hints[2][2][2];		/* on each page, the middles of the cross and of the triangle */
	short shift[2];				/* the looks' lines are a little higher in one picture */
	short symbols;				/* L2, R2, L2+R2 start after this */
	Rect texts[TEXTS][2];		/* in the first picture down to ANALOG_STEER, in the second from RUN; in one or two lines */
};
static const Version s_versions[] = {
	{ /* English */ { 0x4F43AAC5, 0x8BF9CF27 }, { { { 151, 404 }, { 152, 436 } }, { { 151, 404 }, { 152, 436 } } }, { 0, 0 }, 530, {
		{ { 530, 258, 592, 274 } }, { { 486, 308, 592, 324 } }, { { 547, 208, 592, 224 } },
		{ { 532, 158, 592, 174 } }, { { 164, 95, 227, 111 } }, { { 424, 95, 452, 111 } },
		{ { 240, 138, 311, 154 } }, { { 352, 138, 386, 154 } }, { { 78, 156, 127, 173 } },
		{ { 77, 350, 167, 364 } },
		{ { 78, 156, 100, 172 } }, { { 130, 299, 223, 314 } }, { { 379, 112, 470, 128 }, { 470, 112, 545, 128 } },
		{ { 94, 98, 173, 114 } }, { { 239, 174, 311, 190 } }, { { 340, 174, 375, 190 } },
		{ { 77, 220, 131, 236 } }, { { 78, 348, 231, 364 } } } },
	{ /* American */ { 0x4F43AAC5, 0x55AAAD13 }, { { { 151, 404 }, { 151, 436 } }, { { 151, 402 }, { 152, 434 } } }, { 0, -2 }, 530, {
		{ { 530, 258, 592, 274 } }, { { 486, 308, 592, 324 } }, { { 547, 208, 592, 224 } },
		{ { 532, 158, 592, 174 } }, { { 164, 95, 227, 111 } }, { { 424, 95, 452, 111 } },
		{ { 240, 138, 311, 154 } }, { { 352, 138, 386, 154 } }, { { 78, 156, 127, 173 } },
		{ { 77, 350, 167, 364 } },
		{ { 78, 154, 100, 170 } }, { { 130, 296, 225, 312 } }, { { 379, 110, 470, 126 }, { 470, 110, 545, 126 } },
		{ { 94, 96, 173, 111 } }, { { 239, 172, 310, 188 } }, { { 340, 172, 375, 188 } },
		{ { 77, 218, 131, 234 } }, { { 78, 346, 230, 362 } } } },
	{ /* French */ { 0x0648803A, 0x47ABC5E6 }, { { { 147, 404 }, { 150, 436 } }, { { 134, 404 }, { 137, 436 } } }, { 0, 0 }, 536, {
		{ { 520, 248, 592, 264 } }, { { 458, 298, 593, 315 } }, { { 470, 198, 592, 214 } },
		{ { 524, 148, 592, 165 } }, { { 141, 93, 247, 110 }, { 161, 111, 229, 126 } }, { { 420, 93, 459, 109 } },
		{ { 248, 138, 317, 155 }, { 265, 156, 303, 171 } }, { { 338, 138, 372, 154 } }, { { 68, 156, 120, 171 } },
		{ { 67, 350, 181, 365 } },
		{ { 66, 155, 107, 172 } }, { { 124, 298, 230, 313 } }, { { 313, 112, 458, 128 }, { 458, 112, 545, 128 } },
		{ { 67, 96, 176, 112 } }, { { 245, 168, 314, 185 }, { 262, 186, 300, 201 } }, { { 335, 168, 369, 184 } },
		{ { 66, 220, 97, 236 } }, { { 66, 348, 162, 364 }, { 162, 348, 231, 364 } } } },
	{ /* German */ { 0xE19192C0, 0xCEBD3B28 }, { { { 269, 404 }, { 154, 436 } }, { { 259, 404 }, { 154, 436 } } }, { 0, 0 }, 543, {
		{ { 519, 258, 598, 274 } }, { { 421, 308, 494, 324 }, { 494, 308, 598, 324 } }, { { 531, 206, 598, 224 } },
		{ { 530, 158, 598, 174 } }, { { 156, 95, 250, 112 } }, { { 424, 95, 452, 112 } },
		{ { 231, 138, 315, 154 } }, { { 342, 138, 377, 154 } }, { { 78, 156, 125, 173 } },
		{ { 77, 350, 177, 365 } },
		{ { 64, 156, 107, 172 } }, { { 126, 298, 226, 313 } }, { { 377, 111, 440, 130 }, { 440, 111, 549, 130 } },
		{ { 102, 98, 165, 115 } }, { { 231, 174, 315, 190 } }, { { 342, 174, 377, 190 } },
		{ { 65, 220, 115, 238 } }, { { 65, 348, 179, 366 }, { 179, 348, 247, 366 } } } },
	{ /* Italian */ { 0x65DEB5DA, 0x2963A9AC }, { { { 193, 404 }, { 196, 436 } }, { { 151, 404 }, { 196, 436 } } }, { 0, 0 }, 530, {
		{ { 541, 258, 592, 274 } }, { { 505, 308, 590, 324 }, { 547, 326, 592, 342 } }, { { 522, 208, 592, 224 } },
		{ { 517, 158, 592, 174 } }, { { 159, 95, 258, 111 } }, { { 386, 95, 500, 111 } },
		{ { 252, 131, 306, 148 }, { 265, 150, 296, 165 } }, { { 338, 138, 373, 154 } }, { { 78, 156, 118, 172 } },
		{ { 77, 350, 172, 365 } },
		{ { 70, 156, 101, 172 } }, { { 125, 301, 232, 315 } }, { { 348, 112, 452, 128 }, { 452, 112, 545, 128 } },
		{ { 99, 97, 173, 113 } }, { { 253, 167, 307, 184 }, { 265, 186, 296, 201 } }, { { 340, 174, 374, 190 } },
		{ { 70, 220, 159, 236 } }, { { 70, 348, 205, 364 }, { 70, 366, 111, 381 } } } },
	{ /* Spanish */ { 0x90935D74, 0xD8E72FA7 }, { { { 147, 404 }, { 152, 436 } }, { { 150, 404 }, { 152, 436 } } }, { 0, 0 }, 543, {
		{ { 542, 258, 592, 274 } }, { { 493, 308, 592, 325 }, { 514, 325, 592, 342 } }, { { 542, 208, 592, 225 } },
		{ { 511, 158, 592, 174 } }, { { 164, 94, 246, 111 } }, { { 421, 95, 458, 111 } },
		{ { 196, 138, 240, 154 }, { 242, 138, 316, 154 } }, { { 346, 138, 381, 154 } }, { { 78, 155, 131, 172 } },
		{ { 77, 350, 185, 366 } },
		{ { 58, 156, 98, 172 } }, { { 122, 298, 231, 314 } }, { { 311, 111, 407, 128 }, { 409, 111, 545, 128 } },
		{ { 100, 98, 172, 114 } }, { { 232, 174, 311, 190 } }, { { 340, 174, 375, 190 } },
		{ { 58, 219, 111, 236 } }, { { 58, 347, 149, 364 }, { 151, 347, 222, 364 } } } },
};

struct Color { int r, g, b; };
static int sum(const Color& c) { return c.r + c.g + c.b; }
static int distance(const Color& a, const Color& b)
{
	return (a.r - b.r) * (a.r - b.r) + (a.g - b.g) * (a.g - b.g) + (a.b - b.b) * (a.b - b.b);
}

struct Picture
{
	u8* file;
	u8 pixels[H][W];
	Color colors[16];
	int white;
};
struct Work
{
	Picture pictures[2];
	Color page[H][W];
	u8 exact[H][W];				/* texts and lines: not dithered */
	u8 marks[H][W];
	u8 art[ART_SIZE];
};

static u8* at(u8* file, int x, int y) { return file + (y / 256 * 3 + x / 256) * TILE + y % 256 * 128 + x % 256 / 2; }

static void read_picture(Picture& p)
{
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++) p.pixels[y][x] = x & 1 ? *at(p.file, x, y) >> 4 : *at(p.file, x, y) & 15;
	p.white = 0;
	for (int i = 0; i < 16; i++)
	{
		const int v = p.file[PALETTE + i * 2] | p.file[PALETTE + i * 2 + 1] << 8;
		const Color c = { (v & 31) * 255 / 31, (v >> 5 & 31) * 255 / 31, (v >> 10 & 31) * 255 / 31 };
		p.colors[i] = c;
		if (sum(c) > sum(p.colors[p.white])) p.white = i;
	}
}

/* See pack() in page_art.py. */
static void unpack_art(u8* out)
{
	const u8* end = out + ART_SIZE;
	for (const u8* in = s_art; out < end; )
	{
		int c = *in++;
		if (c < 128) for (c++; c; c--) *out++ = *in++;
		else
		{
			const u8* from = out - (in[0] | in[1] << 8);
			in += 2;
			for (c -= 124; c; c--) *out++ = *from++;
		}
	}
}

/* Wipes out white texts and lines: the picture around, seen in eight directions. */
static void erase(Work& w, const Picture& p, int x0, int y0, int x1, int y1)
{
	memset(w.marks, 0, sizeof(w.marks));
	for (int y = y0; y < y1; y++)
		for (int x = x0; x < x1; x++)
			if (p.pixels[y][x] == p.white)
				for (int j = -3; j <= 3; j++)
					for (int i = -3; i <= 3; i++)
						if ((unsigned)(x + i) < W && (unsigned)(y + j) < H) w.marks[y + j][x + i] = 1;
	for (int y = y0 < 3 ? 0 : y0 - 3; y < y1 + 3 && y < H; y++)
		for (int x = x0 < 3 ? 0 : x0 - 3; x < x1 + 3 && x < W; x++)
		{
			if (!w.marks[y][x]) continue;
			int weights = 0;
			Color c = {};
			for (int d = 0; d < 9; d++)
			{
				const int dx = d % 3 - 1, dy = d / 3 - 1;
				if (!dx && !dy) continue;
				for (int k = 1; k < 40; k++)
				{
					const int i = x + dx * k, j = y + dy * k;
					if ((unsigned)i >= W || (unsigned)j >= H) break;
					if (w.marks[j][i]) continue;
					const Color& from = p.colors[p.pixels[j][i]];
					const int weight = 4096 / (k * k);
					c.r += from.r * weight; c.g += from.g * weight; c.b += from.b * weight;
					weights += weight;
					break;
				}
			}
			if (!weights) continue;
			c.r /= weights; c.g /= weights; c.b /= weights;
			w.page[y][x] = c;
		}
}

static void blend(Color& c, const Color& over, int part, int whole)
{
	c.r += (over.r - c.r) * part / whole;
	c.g += (over.g - c.g) * part / whole;
	c.b += (over.b - c.b) * part / whole;
}

/* One of page_art.h's drawings: colours, then opacities from 0 to 7. */
static void draw(Work& w, const u8* art, int size, int width, int height, int x0, int y0, bool frames)
{
	for (int y = 0; y < height; y++)
		for (int x = 0; x < width; x++, art++)
		{
			const int i = x0 + x, j = y0 + y;
			if (!art[size] || (unsigned)i >= W || (unsigned)j >= H) continue;
			if (!frames && (j >= HINTS_Y || (i >= LOOKS_X && i < LOOKS_X1 && j >= LOOKS_Y))) continue;
			const u8* c = s_artPalette + *art * 3;
			const Color over = { c[0], c[1], c[2] };
			blend(w.page[j][i], over, art[size], 7);
			w.exact[j][i] = 0;
		}
}

static void draw_controller(Work& w)
{
	static const Color dark = { 14, 14, 11 };
	const u8* shadow = w.art + 2 * (ART_W * ART_H + CELL * CELL * CELLS);
	for (int y = ART_Y; y < ART_Y + ART_H; y++)
		for (int x = ART_X; x < ART_X + ART_W; x++, shadow++)
			if (y < HINTS_Y && !(x >= LOOKS_X && x < LOOKS_X1 && y >= LOOKS_Y)) blend(w.page[y][x], dark, *shadow, 15);
	draw(w, w.art, ART_W * ART_H, ART_W, ART_H, ART_X, ART_Y, false);
}

static void draw_cell(Work& w, int cell, int x, int y)
{
	draw(w, w.art + 2 * ART_W * ART_H + cell * CELL * CELL, CELL * CELL * CELLS, CELL, CELL, x - CELL / 2, y - CELL / 2, true);
}

static void put(Work& w, int x, int y, const Color& c)
{
	if ((unsigned)x >= W || (unsigned)y >= H) return;
	w.page[y][x] = c;
	w.exact[y][x] = 1;
}

static const Color s_black = { 8, 8, 8 }, s_white = { 246, 246, 246 };

/* A text's own pixels: white ones, then the softer ones that make edges and accents. */
enum { SOFT = 1, WHITE = 2 };
static int around(const Work& w, int x, int y)
{
	int n = 0;
	for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) n += w.marks[y + j][x + i] == WHITE;
	return n;
}

static void find_text(Work& w, const Picture& p, const Rect& r)
{
	for (int y = r.y0 - 1; y <= r.y1; y++)
		for (int x = r.x0 - 1; x <= r.x1; x++)
			w.marks[y][x] = x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1 && p.pixels[y][x] == p.white ? WHITE : 0;
	for (int x = r.x0; x < r.x1; x++)
	{
		/* The PlayStation's pad behind these letters? It's as light as their edges: only what's well surrounded, then. */
		int light = 0, all = 0;
		for (int i = x - 9 < r.x0 ? r.x0 : x - 9; i < x + 10 && i < r.x1; i++)
			for (int y = r.y0; y < r.y1; y++, all++) light += sum(p.colors[p.pixels[y][i]]) > 300;
		const bool pad = light * 100 > all * 58;
		for (int y = r.y0; y < r.y1; y++)
		{
			if (w.marks[y][x] == WHITE) continue;
			const int s = sum(p.colors[p.pixels[y][x]]);
			if (pad) { if (s > 480 && s < 700 && around(w, x, y) >= (s > 550 ? 2 : 4)) w.marks[y][x] = SOFT; }
			else if (s > 340 && s < 700 && around(w, x, y)) w.marks[y][x] = SOFT;
			else if (!pad) w.marks[y][x] |= 4;		/* may be an accent */
		}
	}
	for (int k = 0; k < 3; k++)			/* accents: up from what touches the letters */
		for (int y = r.y0; y < r.y1 - 1; y++)
			for (int x = r.x0; x < r.x1; x++)
			{
				const int s = sum(p.colors[p.pixels[y][x]]);
				if (w.marks[y][x] != 4 || s <= 340 || s >= 700) continue;
				for (int i = -1; i <= 1; i++) if ((w.marks[y + 1][x + i] & 3) && x + i >= r.x0 && x + i < r.x1) w.marks[y][x] = SOFT;
			}
	for (int y = r.y0; y < r.y1; y++) for (int x = r.x0; x < r.x1; x++) w.marks[y][x] &= 3;
}

enum { LEFT, MIDDLE, RIGHT };
struct Span { int x0, x1; };

static Span draw_line_of_text(Work& w, const Picture& p, const Rect& r, int x, int y, int side)
{
	find_text(w, p, r);
	int x0 = r.x1, x1 = r.x0;
	for (int j = r.y0; j < r.y1; j++)
		for (int i = r.x0; i < r.x1; i++)
			if (w.marks[j][i]) { if (i < x0) x0 = i; if (i >= x1) x1 = i + 1; }
	Span s;
	s.x0 = side == LEFT ? x : side == RIGHT ? x - (x1 - x0) : x - (x1 - x0) / 2;
	s.x1 = s.x0 + x1 - x0;
	static const signed char shadow[8][2] = { { -1, 0 }, { 0, -1 }, { 1, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 }, { 1, 2 }, { 2, 2 } };
	for (int pass = 0; pass < 2; pass++)
		for (int j = r.y0; j < r.y1; j++)
			for (int i = r.x0; i < r.x1; i++)
			{
				if (!w.marks[j][i]) continue;
				const int a = s.x0 + i - x0, b = y + j - r.y0;
				if (pass) put(w, a, b, w.marks[j][i] == WHITE ? s_white : p.colors[p.pixels[j][i]]);
				else for (int k = 0; k < 8; k++) put(w, a + shadow[k][0], b + shadow[k][1], s_black);
			}
	return s;
}

/* Two pixels thick, with a shadow. */
static void draw_line(Work& w, int x0, int y0, int x1, int y1)
{
	const int dx = x1 - x0, dy = y1 - y0, n = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
	for (int pass = 0; pass < 2; pass++)
		for (int k = 0; k <= n; k++)
		{
			const int x = x0 + (n ? dx * k / n : 0) + !pass, y = y0 + (n ? dy * k / n : 0) + !pass;
			for (int d = 0; d < 4; d++) put(w, x + (d & 1), y + (d >> 1), pass ? s_white : s_black);
		}
}

/* Where the controller has its labels: beside each control, a line going there through (bend, the label's height). */
enum { S_LT, S_LB, S_LS, S_DPAD, S_BACK, S_START, S_RT, S_RB, S_Y, S_B, S_A, S_X, S_RS, SLOTS };
struct Slot { int side, y, bend, x1, y1; };
static const Slot s_slots[SLOTS] = {
	{ LEFT, 120, 222, 222, 126 }, { LEFT, 152, 205, 205, 160 }, { LEFT, 224, 205, 217, 220 }, { LEFT, 296, 228, 240, 280 },
	{ MIDDLE, 135, 283, 283, 208 }, { MIDDLE, 135, 357, 357, 208 },
	{ RIGHT, 120, 418, 418, 126 }, { RIGHT, 152, 435, 435, 160 }, { RIGHT, 190, 440, 437, 190 }, { RIGHT, 218, 463, 462, 218 },
	{ RIGHT, 244, 440, 437, 244 }, { RIGHT, 262, 406, 405, 229 }, { RIGHT, 298, 410, 402, 287 } };
enum { LEFT_X = 50, RIGHT_X = 592, LINE_HEIGHT = 17 };

static int slot_of(int control)
{
	static const signed char buttons[PAD_BUTTONS] = { S_A, S_B, S_X, S_Y, S_BACK, -1, S_START, S_LS, S_RS, S_LB, S_RB, S_DPAD, S_DPAD, S_DPAD, S_DPAD };
	static const signed char axes[PAD_AXES] = { S_LS, S_LS, S_RS, S_RS, S_LT, S_RT };
	if (control < 0) return -1;
	if (control & CONTROLLER_MAP_FLAG_AXIS) return (control & 0xFF) < PAD_AXES ? axes[control & 0xFF] : -1;
	return control < PAD_BUTTONS ? buttons[control] : -1;
}

struct Label { int text, controls[2]; };

static void draw_labels(Work& w, const Version& v, const Label* labels, int count)
{
	int next[3] = { 0, 0, 0 };		/* below the last label of each side; the middle has its own */
	for (int s = 0; s < SLOTS; s++)
	{
		const Slot& slot = s_slots[s];
		int bottom = slot.y + 1;
		for (int l = 0; l < count; l++)
		{
			if (slot_of(labels[l].controls[0]) != s && slot_of(labels[l].controls[1]) != s) continue;
			const int text = labels[l].text;
			const Rect* r = v.texts[text];
			const Picture& p = w.pictures[text >= RUN];
			const int lines = r[1].x1 ? 2 : 1;
			if (slot.side == MIDDLE)		/* upwards, the line from the lowest */
			{
				int x = slot.bend, y = bottom - LINE_HEIGHT * lines + 1;
				if (s == S_BACK) x -= 6; else x += 3;
				for (int i = 0; i < lines; i++) draw_line_of_text(w, p, r[i], x, y + i * LINE_HEIGHT, MIDDLE);
				if (bottom == slot.y + 1) draw_line(w, slot.bend, slot.y + 3, slot.x1, slot.y1);
				bottom = y - 2;
				continue;
			}
			/* The line starts from the middle of a text on the left, from the first of its lines on the right. */
			int y = slot.y - (slot.side == LEFT ? LINE_HEIGHT * lines / 2 : LINE_HEIGHT / 2);
			if (y < next[slot.side]) y = next[slot.side];
			next[slot.side] = y + LINE_HEIGHT * lines;
			Span all = { W, 0 };
			for (int i = 0; i < lines; i++)
			{
				const Span one = draw_line_of_text(w, p, r[i], slot.side == LEFT ? LEFT_X : RIGHT_X, y + i * LINE_HEIGHT, slot.side);
				if (one.x1 > all.x1) all.x1 = one.x1;
				if (!i) all.x0 = one.x0;
			}
			y += slot.side == LEFT ? LINE_HEIGHT * lines / 2 : LINE_HEIGHT / 2;
			const int from = slot.side == LEFT ? all.x1 + 5 : all.x0 - 6;
			if (slot.side == LEFT ? from < slot.bend : from > slot.bend)
			{
				draw_line(w, from, y, slot.bend, y);
				draw_line(w, slot.bend, y, slot.x1, slot.y1);
			}
			else draw_line(w, from, y, slot.x1, slot.y1);
		}
	}
}

/* A control alone, as in "Press (A)". */
static void draw_control(Work& w, int control, int x, int y, bool big)
{
	if (control < 0) return;
	if (control & CONTROLLER_MAP_FLAG_AXIS)
	{
		const int axis = control & 0xFF, back = control & CONTROLLER_MAP_FLAG_INVERSE ? 1 : 0;
		if (axis >= 4) { draw_cell(w, BUMPERS + 2 + (axis & 1), x, y); return; }
		draw_cell(w, STICKS + axis / 2, x, y);
		const int away = back ? -16 : 16;
		draw_cell(w, ARROWS + (axis & 1) * 2 + !back, axis & 1 ? x : x + away, axis & 1 ? y + away : y);
		return;
	}
	if (control < 4) draw_cell(w, (big ? BIG : SMALL) + control, x, y);
	else if (control == 4 || control == 6) draw_cell(w, BACK_START + (control == 6), x, y);
	else if (control == 7 || control == 8) draw_cell(w, STICKS + control - 7, x, y);
	else if (control == 9 || control == 10) draw_cell(w, BUMPERS + control - 9, x, y);
	else if (control >= 11 && control < PAD_BUTTONS)
	{
		static const signed char arrows[4] = { 2, 3, 0, 1 }, away[4][2] = { { 0, -16 }, { 0, 16 }, { -16, 0 }, { 16, 0 } };
		draw_cell(w, DPAD, x, y);
		draw_cell(w, ARROWS + arrows[control - 11], x + away[control - 11][0], y + away[control - 11][1]);
	}
}

static void draw_look(Work& w, int map, int y)
{
	const int a = Pad_Control(map, 0), b = Pad_Control(map, 1);
	if (b < 0) { draw_control(w, a, 560, y, false); return; }
	draw_control(w, a, 549, y, false);
	/* room for an arrow below, inside the frame */
	draw_control(w, b, 573, b & CONTROLLER_MAP_FLAG_AXIS && b & 1 ? y + (b & CONTROLLER_MAP_FLAG_INVERSE ? 4 : -4) : y, false);
}

/* Back to 16 colours: the four buttons' and two greys take the place of the six most coloured. */
static void write_page(Work& w, const Picture& p, u8* out)
{
	static const Color buttons[6] = { { 98, 190, 50 }, { 214, 52, 40 }, { 48, 112, 214 }, { 238, 186, 36 }, { 214, 214, 210 }, { 84, 84, 80 } };
	Color colors[16];
	memcpy(colors, p.colors, sizeof(colors));
	memcpy(out + PALETTE, p.file + PALETTE, 32);
	unsigned taken = 0;
	for (int n = 0; n < 6; n++)
	{
		int best = -1, most = -1;
		for (int i = 0; i < 16; i++)
		{
			const Color& c = p.colors[i];
			const int high = c.r > c.g ? (c.r > c.b ? c.r : c.b) : c.g > c.b ? c.g : c.b, low = c.r < c.g ? (c.r < c.b ? c.r : c.b) : c.g < c.b ? c.g : c.b;
			if (!(taken >> i & 1) && high - low > most) most = high - low, best = i;
		}
		taken |= 1 << best;
		colors[best] = buttons[n];
		const int v = (buttons[n].r * 31 + 127) / 255 | (buttons[n].g * 31 + 127) / 255 << 5 | (buttons[n].b * 31 + 127) / 255 << 10;
		u8* entry = out + PALETTE + best * 2;
		entry[0] = v; entry[1] = v >> 8 | (entry[1] & 0x80);
	}

	/* For a colour, the two nearest, and how far it is from the first to the second, in 32nds. */
	struct Known { int key; u8 first, second, part; };
	enum { KNOWN = 4096 };
	static Known known[KNOWN];
	memset(known, 0xFF, sizeof(known));
	static const u8 bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++)
		{
			const Color& c = w.page[y][x];
			const int key = c.r << 16 | c.g << 8 | c.b;
			Known& k = known[(unsigned)key * 2654435761u >> 20];
			if (k.key != key)
			{
				int first = 0, second = -1;
				for (int i = 1; i < 16; i++)
				{
					if (distance(colors[i], c) < distance(colors[first], c)) second = first, first = i;
					else if (second < 0 || distance(colors[i], c) < distance(colors[second], c)) second = i;
				}
				const Color& a = colors[first];
				const Color& b = colors[second];
				const int whole = distance(a, b);
				const int part = (b.r - a.r) * (c.r - a.r) + (b.g - a.g) * (c.g - a.g) + (b.b - a.b) * (c.b - a.b);
				k.key = key; k.first = first; k.second = second;
				k.part = whole && part > 0 ? part * 32 / whole : 0;
			}
			const int color = !w.exact[y][x] && k.part > 2 * bayer[(y & 3) * 4 + (x & 3)] + 1 ? k.second : k.first;
			u8* to = at(out, x, y);
			*to = x & 1 ? (*to & 15) | color << 4 : (*to & 0xF0) | color;
		}
}

static unsigned hash(const u8* data)
{
	unsigned h = 2166136261u;
	for (int i = 0; i < PAGE_SIZE; i++) h = (h ^ data[i]) * 16777619u;
	return h;
}

bool Page_Make(int page, unsigned char* car, unsigned char* tanner, unsigned char* out)
{
	const unsigned hashes[2] = { hash(car), hash(tanner) };
	const Version* v = 0;
	for (unsigned i = 0; i < sizeof(s_versions) / sizeof(*s_versions); i++)
		if (hashes[0] == s_versions[i].hash[0] && hashes[1] == s_versions[i].hash[1]) v = &s_versions[i];
	if (!v) return false;
	Work* work = (Work*)malloc(sizeof(Work));
	if (!work) return false;
	Work& w = *work;
	w.pictures[0].file = car;
	w.pictures[1].file = tanner;
	for (int i = 0; i < 2; i++) read_picture(w.pictures[i]);
	unpack_art(w.art);
	memset(w.exact, 0, sizeof(w.exact));

	const Picture& p = w.pictures[page];
	for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) w.page[y][x] = p.colors[p.pixels[y][x]];
	erase(w, p, 0, 88, LOOKS_X, HINTS_Y);
	erase(w, p, LOOKS_X, 88, W, LOOKS_Y);
	erase(w, p, v->symbols, LOOKS_Y + 5, 584, LOOKS_Y1 - 8);
	draw_controller(w);

	const PsyXControllerMapping& m = g_gcGameMappings;
#define CONTROLS(map) { Pad_Control(map, 0), Pad_Control(map, 1) }
	const Label in_car[] = { { ACCELERATE, CONTROLS(m.gc_cross) }, { BRAKE, CONTROLS(m.gc_square) }, { BURNOUT, CONTROLS(m.gc_circle) },
		{ HANDBRAKE, CONTROLS(m.gc_triangle) }, { HARD_STEER, CONTROLS(m.gc_l1) }, { HORN, CONTROLS(m.gc_r1) },
		{ GET_OUT, CONTROLS(m.gc_r3) }, { CAR_VIEW, CONTROLS(m.gc_select) }, { CAR_PAUSE, CONTROLS(m.gc_start) },
		{ ANALOG_STEER, CONTROLS(m.gc_axis_left_x) }, { STEER, CONTROLS(m.gc_dpad_left) } };
	const Label on_foot[] = { { RUN, CONTROLS(m.gc_cross) }, { WALK_BACK, CONTROLS(m.gc_square) }, { ACTION, CONTROLS(m.gc_triangle) },
		{ GET_OUT, CONTROLS(m.gc_r3) }, { TANNER_VIEW, CONTROLS(m.gc_select) }, { TANNER_PAUSE, CONTROLS(m.gc_start) },
		{ ANALOG_DIRECTION, CONTROLS(m.gc_axis_left_x) }, { DIRECTION, CONTROLS(m.gc_dpad_left) } };
	if (page) draw_labels(w, *v, on_foot, sizeof(on_foot) / sizeof(*on_foot));
	else draw_labels(w, *v, in_car, sizeof(in_car) / sizeof(*in_car));

	const int looks[3] = { m.gc_l2, m.gc_r2, m.gc_l3 };
	for (int i = 0; i < 3; i++) draw_look(w, looks[i], 364 + 32 * i + (i == 2) + v->shift[page]);
	const int hints[2] = { g_gcMenuMappings.gc_cross, g_gcMenuMappings.gc_triangle };
	for (int i = 0; i < 2; i++) draw_control(w, Pad_Control(hints[i], 0), v->hints[page][i][0], v->hints[page][i][1], true);

	memcpy(out, p.file, PAGE_SIZE);
	write_page(w, p, out);
	free(work);
	return true;
}
