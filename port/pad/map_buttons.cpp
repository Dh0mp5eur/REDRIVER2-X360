/* The buttons at the bottom of the full-screen map: which ones, and their drawings (page_art.py). */
#include "map_buttons.h"
#include "page.h"
#include "pad.h"
#include "map_art.h"
#include "PsyX/PsyX_public.h"
#include "PsyX/PsyX_globals.h"

/* page_art.py's order. After STICK_PUSHED and DPAD_PUSHED: left, right, up, down. */
enum { BUTTONS = 0, BUMPERS = 4, TRIGGERS = 6, STICKS = 8, DPAD = 10, BACK = 11, START = 12, STICK_PUSHED = 13, DPAD_PUSHED = 21, DRAWINGS = 25 };
enum { AXIS = CONTROLLER_MAP_FLAG_AXIS, INVERSE = CONTROLLER_MAP_FLAG_INVERSE };

static int drawing_of(int control)
{
	if (control < 0) return -1;
	const int n = control & 0xFF, back = control & INVERSE ? 1 : 0;
	if (control & AXIS)
	{
		if (n >= 4) return n < PAD_AXES && !back ? TRIGGERS + n - 4 : -1;		/* a trigger has one way */
		return STICK_PUSHED + n / 2 * 4 + (n & 1) * 2 + !back;
	}
	if (n < 4) return BUTTONS + n;
	switch (n)
	{
	case 4: return BACK;
	case 6: return START;
	case 7: case 8: return STICKS + n - 7;
	case 9: case 10: return BUMPERS + n - 9;
	case 11: return DPAD_PUSHED + 2;
	case 12: return DPAD_PUSHED + 3;
	case 13: return DPAD_PUSHED;
	case 14: return DPAD_PUSHED + 1;
	}
	return -1;		/* the Guide button: the console keeps it */
}

static int first_of(const int* maps, int count)
{
	for (int m = 0; m < count; m++)
		for (int i = 0; i < 2; i++)
		{
			const int drawing = drawing_of(Pad_Control(maps[m], i));
			if (drawing >= 0) return drawing;
		}
	return -1;
}

/* All four directions on the same drawing's? */
static bool all_on(const int* maps, int first)
{
	for (int m = 0; m < 4; m++)
	{
		bool on = false;
		for (int i = 0; i < 2; i++)
		{
			const int drawing = drawing_of(Pad_Control(maps[m], i));
			on = on || (drawing >= first && drawing < first + 4);
		}
		if (!on) return false;
	}
	return true;
}

int MapButton_Find(int action)
{
	const PsyXControllerMapping& m = g_cfg_controllerMapping;
	/* ControlMenu (pause.c) closes the map with the triangle or the cross; DrawFullscreenMap turns it with the circle. */
	const int back[] = { m.gc_triangle, m.gc_cross };
	if (action == MAP_BACK) return first_of(back, 2);
	if (action == MAP_ROTATE) return first_of(&m.gc_circle, 1);

	const int move[] = { m.gc_dpad_left, m.gc_dpad_right, m.gc_dpad_up, m.gc_dpad_down };
	if (all_on(move, DPAD_PUSHED)) return DPAD;
	for (int s = 0; s < 2; s++) if (all_on(move, STICK_PUSHED + s * 4)) return STICKS + s;
	/* The stick that steers is the D-pad too (MenuStickButtons in pad.c). */
	const int x = Pad_Control(m.gc_axis_left_x, 0), y = Pad_Control(m.gc_axis_left_y, 0);
	if (x >= 0 && y >= 0 && (x & AXIS) && (y & AXIS) && (x & 0xFF) < 4 && (x & 0xFF) / 2 == (y & 0xFF) / 2 && ((x ^ y) & 1))
		return STICKS + (x & 0xFF) / 2;
	return first_of(move, 4);
}

const unsigned char* MapButton_Art(int drawing)
{
	static unsigned art[MAP_ART_SIZE / 4];
	static bool unpacked;
	static_assert(MAP_ART_SIZE == DRAWINGS * MAP_BUTTON_BYTES, "page_art.py");
	if (!unpacked) Page_Unpack(s_art, (unsigned char*)art, MAP_ART_SIZE);
	unpacked = true;
	return (const unsigned char*)art + drawing * MAP_BUTTON_BYTES;
}

/* The D-pad's drawing is 23 pixels of the controller pages wide, the others' 28 (32 with an arrow, so a little smaller). */
int MapButton_Width(int drawing) { return drawing == DPAD ? 199 : 183; }
