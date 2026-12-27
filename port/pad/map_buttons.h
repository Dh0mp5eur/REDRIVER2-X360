/* The buttons at the bottom of the full-screen map (overmap.c), for an Xbox 360 controller. */
#pragma once

enum { MAP_BACK, MAP_ROTATE, MAP_MOVE, MAP_ACTIONS };

/* The drawing of the control that does this, following config.ini's mapping now in use, or -1: nothing does it. */
int MapButton_Find(int action);

/* 16 colours, then 64x64 pixels of 4 bits, as LoadImage takes them on every machine. */
enum { MAP_BUTTON_COLORS = 32, MAP_BUTTON_BYTES = 32 + 2048 };
const unsigned char* MapButton_Art(int drawing);

/* How wide it is on the 320-pixel screen, in 8ths. */
int MapButton_Width(int drawing);
