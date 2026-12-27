/* Usage: map-test. The buttons shown at the bottom of the full-screen map (port/pad/map_buttons.cpp), for
 * known layouts, then for random ones: the one shown must do it, through Pad_Convert, and none is shown only
 * if none does. Prints the drawings' sum, which must be the same as x86 and PowerPC. See map.sh. */
#include <stdio.h>
#include <stdlib.h>
#include "../pad/map_buttons.h"
#include "../pad/pad.h"
#include "PsyX/PsyX_public.h"
#include "PsyX/PsyX_globals.h"

PsyXControllerMapping g_gcGameMappings, g_gcMenuMappings;

/* In the order of the drawings; no control for the D-pad alone. */
static const char* const s_names[25] = { "a", "b", "x", "y", "leftshoulder", "rightshoulder", "lefttrigger", "righttrigger",
	"leftstick", "rightstick", "dpad", "back", "start", "-leftx", "leftx", "-lefty", "lefty", "-rightx", "rightx", "-righty", "righty",
	"dpleft", "dpright", "dpup", "dpdown" };
enum { TRIANGLE = 0x1000, CIRCLE = 0x2000, CROSS = 0x4000, UP = 0x10, RIGHT = 0x20, DOWN = 0x40, LEFT = 0x80 };
static int s_failures;

static const char* name(int drawing) { return drawing < 0 ? "none" : s_names[drawing]; }

/* What the game gets while one control is held: the 16 buttons, and the left stick's ways as the D-pad's. */
static unsigned press(const char* control)
{
	const int c = PsyX_LookupGameControllerMapping(control, -1);
	PadState none = {}, s = {};
	if (c & CONTROLLER_MAP_FLAG_AXIS) s.axes[c & 0xFF] = c & CONTROLLER_MAP_FLAG_INVERSE ? -32767 : 32767;
	else s.buttons = 1u << c;
	PADRAW pad = {};
	Pad_Convert(0, none, &pad); Pad_Convert(0, s, &pad);
	unsigned held = ~(pad.buttons[0] | pad.buttons[1] << 8) & 0xFFFF;
	if (pad.analog[2] < 56) held |= LEFT;
	if (pad.analog[2] > 200) held |= RIGHT;
	if (pad.analog[3] < 56) held |= UP;
	if (pad.analog[3] > 200) held |= DOWN;
	return held;
}

static bool does(int drawing, unsigned action)
{
	unsigned got = 0;
	if (action == (UP | DOWN | LEFT | RIGHT) && drawing >= 8 && drawing <= 10)
	{
		const int first = drawing == 10 ? 21 : drawing == 8 ? 13 : 17;
		for (int i = 0; i < 4; i++) got |= press(s_names[first + i]) & action;
		if (got == action) return true;		/* otherwise it's pressed, for one way */
		if (drawing == 10) return false;
	}
	return (press(s_names[drawing]) & action) != 0;
}

static void check(const char* what)
{
	static const unsigned actions[MAP_ACTIONS] = { TRIANGLE | CROSS, CIRCLE, UP | DOWN | LEFT | RIGHT };
	for (int a = 0; a < MAP_ACTIONS; a++)
	{
		const int shown = MapButton_Find(a);
		bool ok = shown >= 0 && does(shown, actions[a]);
		if (shown < 0)
		{
			ok = true;
			for (int d = 0; d < 25; d++) if (d != 10 && does(d, actions[a])) ok = false;
		}
		if (!ok) { s_failures++; printf("FAIL %s: action %d shows %s\n", what, a, name(shown)); }
	}
}

static void layout(const char* what, const char* triangle, const char* cross, const char* circle, const char* up, const char* down,
	const char* left, const char* right, const char* x, const char* y, const char* expected)
{
	PsyXControllerMapping& m = g_cfg_controllerMapping;
	m.gc_triangle = PsyX_LookupGameControllerMapping(triangle, -1); m.gc_cross = PsyX_LookupGameControllerMapping(cross, -1);
	m.gc_circle = PsyX_LookupGameControllerMapping(circle, -1);
	m.gc_dpad_up = PsyX_LookupGameControllerMapping(up, -1); m.gc_dpad_down = PsyX_LookupGameControllerMapping(down, -1);
	m.gc_dpad_left = PsyX_LookupGameControllerMapping(left, -1); m.gc_dpad_right = PsyX_LookupGameControllerMapping(right, -1);
	m.gc_axis_left_x = PsyX_LookupGameControllerMapping(x, -1); m.gc_axis_left_y = PsyX_LookupGameControllerMapping(y, -1);
	check(what);
	if (!expected) return;
	char got[80];
	snprintf(got, sizeof(got), "%s %s %s", name(MapButton_Find(MAP_BACK)), name(MapButton_Find(MAP_ROTATE)), name(MapButton_Find(MAP_MOVE)));
	bool same = true;
	for (int i = 0; got[i] || expected[i]; i++) if (got[i] != expected[i]) { same = false; break; }
	if (!same) s_failures++;
	printf("%s %s: %s\n", same ? "OK" : "FAIL", what, got);
}

int main()
{
#define PAD "dpup", "dpdown", "dpleft", "dpright"
#define STICK "leftx", "lefty"
	check("without config.ini");
	layout("config.ini", "b", "a", "y", PAD, STICK, "b y dpad");
	layout("up to 0.10", "y", "a", "b", PAD, STICK, "y b dpad");
	layout("changed", "leftshoulder", "a", "righttrigger", PAD, STICK, "leftshoulder righttrigger dpad");
	layout("no triangle", "NONE", "a", "y", PAD, STICK, "a y dpad");
	layout("two each", "x+b", "a", "-righty+y", "y+dpup", "a+dpdown", "x+dpleft", "b+dpright", STICK, "x -righty dpad");
	layout("no rotation", "b", "a", "NONE", PAD, STICK, "b none dpad");
	layout("no D-pad", "b", "a", "y", "NONE", "NONE", "NONE", "NONE", STICK, "b y leftstick");
	layout("right stick", "b", "a", "leftstick", "-righty", "righty", "-rightx", "rightx", STICK, "b leftstick rightstick");
	layout("swapped sticks", "b", "a", "y", "NONE", "dpdown", "dpleft", "dpright", "rightx", "righty", "b y rightstick");
	layout("one way", "back", "a", "start", "NONE", "NONE", "NONE", "dpright", "NONE", "NONE", "back start dpright");
	layout("nothing", "NONE", "NONE", "NONE", "NONE", "NONE", "NONE", "NONE", "NONE", "NONE", "none none none");
	layout("guide", "guide", "NONE", "guide+x", PAD, STICK, "none x dpad");

	unsigned random = 1;
	for (int n = 0; n < 20000; n++)
	{
		char names[9][40];
		for (int i = 0; i < 9; i++)
		{
			const char* two[2];
			for (int k = 0; k < 2; k++)
			{
				random = random * 1103515245 + 12345;
				const int d = (random >> 16) % 25;
				two[k] = i >= 7 && d >= 6 && d != 10 ? s_names[13 + d % 8] : d == 10 ? "NONE" : s_names[d];
			}
			random = random * 1103515245 + 12345;
			const bool both = i < 7 && (random >> 16) % 3 == 0;
			snprintf(names[i], sizeof(names[i]), both ? "%s+%s" : "%s", two[0], two[1]);
		}
		char what[400];
		snprintf(what, sizeof(what), "triangle=%s cross=%s circle=%s up=%s down=%s left=%s right=%s x=%s y=%s", names[0], names[1], names[2],
			names[3], names[4], names[5], names[6], names[7], names[8]);
		layout(what, names[0], names[1], names[2], names[3], names[4], names[5], names[6], names[7], names[8], 0);
		if (s_failures > 10) break;
	}
	unsigned sum = 0;
	for (int d = 0; d < 25; d++) for (int i = 0; i < MAP_BUTTON_BYTES; i++) sum = sum * 31 + MapButton_Art(d)[i];
	printf("%s, drawings %08x\n", s_failures ? "FAIL" : "20000 random layouts OK", sum);
	return s_failures != 0;
}
