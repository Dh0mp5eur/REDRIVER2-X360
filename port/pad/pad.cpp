#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pad.h"
#include "PsyX/PsyX_public.h"
#include "PsyX/PsyX_globals.h"

const char* const Pad_ButtonNames[PAD_BUTTONS] = { "a", "b", "x", "y", "back", "guide", "start", "leftstick", "rightstick",
	"leftshoulder", "rightshoulder", "dpup", "dpdown", "dpleft", "dpright" };
static const char* const s_axes[PAD_AXES] = { "leftx", "lefty", "rightx", "righty", "lefttrigger", "righttrigger" };
enum { AXIS = CONTROLLER_MAP_FLAG_AXIS, NONE = -1, LEFT_TRIGGER = 4 };
/* How far an axis goes before it's a button: half the way, a quarter for the triggers, which are pedals. */
enum { PUSHED = 16384, PULLED = 8192 };

bool same_name(const char* a, const char* b)
{
	while (*a && (*a | 32) == (*b | 32)) a++, b++;
	return !*a && !*b;
}

/* What config.ini doesn't set: as in PsyCross. */
static PsyXControllerMapping default_mapping()
{
	PsyXControllerMapping m = {};
	m.gc_cross = 0; m.gc_circle = 1; m.gc_square = 2; m.gc_triangle = 3;
	m.gc_select = 4; m.gc_start = 6; m.gc_l3 = 7; m.gc_r3 = 8; m.gc_l1 = 9; m.gc_r1 = 10;
	m.gc_dpad_up = 11; m.gc_dpad_down = 12; m.gc_dpad_left = 13; m.gc_dpad_right = 14;
	m.gc_axis_left_x = 0 | AXIS; m.gc_axis_left_y = 1 | AXIS; m.gc_axis_right_x = 2 | AXIS; m.gc_axis_right_y = 3 | AXIS;
	m.gc_l2 = 4 | AXIS; m.gc_r2 = 5 | AXIS;
	return m;
}
PsyXControllerMapping g_cfg_controllerMapping = default_mapping();

/* "x+righty": a second control for the same use, in the high half of the mapping. */
enum { SECOND = 0x2000 };
static int first(int map) { return map == NONE ? NONE : map & 0xFFFF; }
static int second(int map) { return map != NONE && map >> 16 & SECOND ? map >> 16 & 0xFFFF & ~SECOND : NONE; }

int Pad_Control(int map, int i) { return i ? second(map) : first(map); }

extern "C" int PsyX_LookupGameControllerMapping(const char* str, int def)
{
	if (!str) return def;
	if (const char* plus = strchr(str, '+'))
	{
		char name[32];
		snprintf(name, sizeof(name), "%.*s", (int)(plus - str), str);
		const int a = PsyX_LookupGameControllerMapping(name, NONE), b = PsyX_LookupGameControllerMapping(plus + 1, NONE);
		return a == NONE || b == NONE ? def : (int)(a | (unsigned)(b | SECOND) << 16);
	}
	if (same_name(str, "NONE")) return NONE;
	int flags = AXIS;
	for (int i = 0; i < PAD_BUTTONS; i++) if (same_name(Pad_ButtonNames[i], str)) return i;
	if (*str == '-') { flags |= CONTROLLER_MAP_FLAG_INVERSE; str++; }
	for (int i = 0; i < PAD_AXES; i++) if (same_name(s_axes[i], str)) return i | flags;
	return def;
}

static int axis(const PadState& s, int map)
{
	map = first(map);
	if (map == NONE || !(map & AXIS) || (map & 0xFF) >= PAD_AXES) return 0;
	const int value = s.axes[map & 0xFF];
	return map & CONTROLLER_MAP_FLAG_INVERSE ? -value : value;
}

static bool pressed(const PadState& s, int map)
{
	if (map == NONE) return false;
	if (pressed(s, second(map))) return true;
	map = first(map);
	if (map & AXIS) return axis(s, map) > ((map & 0xFF) >= LEFT_TRIGGER ? PULLED : PUSHED);
	return map < PAD_BUTTONS && s.buttons >> map & 1;
}

static u_char stick(int value)
{
	if (abs(value) < 7849) return 128;		/* XInput's dead zone for the left stick */
	value = value / 256 + 128;
	return value < 0 ? 0 : value > 255 ? 255 : value;
}

void Pad_Convert(int player, const PadState& state, PADRAW* pad)
{
	const PsyXControllerMapping& m = g_cfg_controllerMapping;
	const int order[16] = { m.gc_select, m.gc_l3, m.gc_r3, m.gc_start, m.gc_dpad_up, m.gc_dpad_right, m.gc_dpad_down, m.gc_dpad_left,
		m.gc_l2, m.gc_r2, m.gc_l1, m.gc_r1, m.gc_triangle, m.gc_circle, m.gc_cross, m.gc_square };

	/* The game changes the mapping when it pauses and goes on. A button held then, which now does something
	 * else, waits to be let go: or the handbrake would leave the pause menu, and "Continue" open a car's door. */
	static int last[2][16];
	static bool known[2];
	static unsigned waiting[2];
	for (int b = 0; b < 16; b++)
	{
		const int now[2] = { first(order[b]), second(order[b]) };
		for (int i = 0; i < 2; i++)
			if (known[player] && order[b] != last[player][b] && now[i] >= 0 && now[i] < PAD_BUTTONS) waiting[player] |= 1 << now[i];
		last[player][b] = order[b];
	}
	known[player] = true;
	waiting[player] &= state.buttons;
	PadState s = state;
	s.buttons &= ~waiting[player];

	unsigned held = 0;
	for (int b = 0; b < 16; b++) if (pressed(s, order[b])) held |= 1 << b;
	pad->buttons[0] = ~held; pad->buttons[1] = ~held >> 8;
	pad->analog[0] = stick(axis(s, m.gc_axis_right_x));
	pad->analog[1] = stick(axis(s, m.gc_axis_right_y));
	pad->analog[2] = stick(axis(s, m.gc_axis_left_x));
	pad->analog[3] = stick(axis(s, m.gc_axis_left_y));
}
