#ifndef HQTEXT_H
#define HQTEXT_H

#include "PsyX/PsyX_render.h"

// The fonts as the game uses them: hqfont.h describes their files
#define HQFONT_FIRST	32
#define HQFONT_TEX_W	256		// a font texture's width, in units of u

struct HQGLYPH
{
	float x, y;			// the picture's corner from the pen, on the base line, in texels
	float advance;		// texels
	u_char u, v, w, h;	// w is 0 without a picture
};

struct HQFONT
{
	TextureID texture;	// 0: not loaded, use the disc's font
	int texHeight;		// in units of v
	HQGLYPH glyphs[256];
};

extern int g_cfg_hdText;	// config.ini's; 0: these load nothing

extern TextureID LoadHQTexture(const char* name);
extern void LoadHQFont(HQFONT* font, const char* name);
extern float HQFontAdvance(const HQFONT* font, u_char chr);
extern bool HQFontQuad(const HQFONT* font, u_char chr, float x, float y, float scaleX, float scaleY, POLY_FT4* poly);

#endif // HQTEXT_H
