/* An Xbox 360 controller as the PlayStation's pad, following config.ini's
 * [controls_game] and [controls_menu]. Shared by the console and the PC builds,
 * whose HOST_PAD360 tests it (port/host/stubs/trace.cpp). */
#pragma once
#include "psx/types.h"
#include "psx/libpad.h"
#include "../pad/PsyX_pad.h"

enum { PAD_BUTTONS = 15, PAD_AXES = 6 };

/* As SDL has them: a bit per button, in the order of Pad_ButtonNames; axes to 32767,
 * down and right positive, in the order leftx lefty rightx righty lefttrigger righttrigger. */
struct PadState { unsigned buttons; int axes[PAD_AXES]; };
extern const char* const Pad_ButtonNames[PAD_BUTTONS];

/* Fills buttons and sticks; to be called once per player at each reading. */
void Pad_Convert(int player, const PadState& state, PADRAW* pad);

/* The controls of a mapping, i = 0 or 1 ("x+righty"): a button's number, an axis's with
 * CONTROLLER_MAP_FLAG_AXIS and perhaps _INVERSE, or -1. */
int Pad_Control(int map, int i);

/* strcasecmp for names: PsyCross has a strings.h of its own, which hides the C library's. */
bool same_name(const char* a, const char* b);
