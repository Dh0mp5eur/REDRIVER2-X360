/* What the system layers call in render_vk.cpp, beside PsyX_render.h's GR_*. */
#pragma once
int Render_Init();
/* Shows the scene's picture; 0 if no scene was begun. */
extern "C" int Render_EndScene();
/* Time the game has spent waiting for its next frame, for the log. */
extern "C" { extern unsigned Render_idleUS; }
/* A picture over the whole width or height of the screen, its pixels square: rows of
 * R, G, B, 255 bytes, w a multiple of 64, h of 8. Within a scene, before its text. */
void Render_Movie(const unsigned char* rgba, int w, int h);
/* A second VRAM, for 4-bit pictures drawn too often to go through the first: sent once, before the
 * scene, or the pass would be begun again. words: w x h PSX pixels, both multiples of 32, put at its
 * top left corner. For SetPsyXTexture, whose size is not used; tpage and clut then point into it. */
unsigned Render_SetPages(const unsigned short* words, int w, int h);
enum { MOVIE_W = 320, MOVIE_H = 256 };	/* the largest */
