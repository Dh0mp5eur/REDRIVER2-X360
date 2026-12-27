// The high-resolution fonts of GFX/HQ: a .fn2 file for the characters' places, a
// .tga for their pictures, both little-endian and made by tools/font_tool.
#include "driver2.h"
#include "C/system.h"
#include "C/dr2endian.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "targa.h"
#include "hqfont.h"
#include "hqtext.h"

int g_cfg_hdText = 0;

// A primitive's u and v are bytes, too coarse for the picture as it is: characters came
// out cut or shifted by up to 3 texels. So they are laid out again, on this grid.
#define GRID		4
#define ATLAS_W		(HQFONT_TEX_W * GRID)

static bool ReadGlyphs(const char* filename, OUT_FN2INFO* info)
{
	OUT_FN2HEADER header;
	OUT_FN2RANGE range;

	FILE* fp = fopen(filename, "rb");
	if (!fp)
		return false;

	// The other ranges are for characters beyond a byte
	const bool good = fread(&header, sizeof(header), 1, fp) == 1 && fread(&range, sizeof(range), 1, fp) == 1 &&
		(SwapLE16(&header, 2), SwapLE16(&range, 2), header.version == FN2_VERSION) &&
		range.start == HQFONT_FIRST && range.count == 256 - HQFONT_FIRST &&
		fread(info, sizeof(OUT_FN2INFO), range.count, fp) == range.count;

	fclose(fp);

	if (good)
		SwapLEFields(info, range.count, "hhhh iiiii");

	return good;
}

static void LoadPath(char* path, const char* name, const char* extension)
{
	sprintf(path, "%sGFX\\HQ\\%s.%s", gDataFolder, name, extension);
	FS_FixPathSlashes(path);
}

TextureID LoadHQTexture(const char* name)
{
	char path[128];
	u_char* data = NULL;
	int width, height, bpp;
	TextureID texture = 0;

	LoadPath(path, name, "tga");

	if (g_cfg_hdText && LoadTGAImage(path, &data, width, height, bpp))
	{
		if (bpp == 32)
			texture = GR_CreateRGBATexture(width, height, data);
		free(data);
	}

	return texture;
}

void LoadHQFont(HQFONT* font, const char* name)
{
	char path[128];
	OUT_FN2INFO info[256 - HQFONT_FIRST];
	u_char* data = NULL;
	int width, height, bpp;

	if (!g_cfg_hdText || font->texture)
		return;

	memset(font, 0, sizeof(*font));

	LoadPath(path, name, "fn2");
	if (!ReadGlyphs(path, info))
		return;

	LoadPath(path, name, "tga");
	if (!LoadTGAImage(path, &data, width, height, bpp))
		return;

	// Rows of characters, each with a transparent texel all around
	int x = 0, y = 0, rowHeight = 0;
	bool good = bpp == 32;

	for (int i = 0; i < 256 - HQFONT_FIRST && good; i++)
	{
		const OUT_FN2INFO* in = &info[i];
		HQGLYPH* out = &font->glyphs[HQFONT_FIRST + i];
		const int w = in->x1 - in->x0, h = in->y1 - in->y0;

		out->advance = in->xadvance;

		if (w <= 0 || h <= 0)
			continue;

		good = in->x1 <= width && in->y1 <= height;

		out->w = (w + 2 + GRID - 1) / GRID;
		out->h = (h + 2 + GRID - 1) / GRID;
		out->x = in->xoff - 1;
		out->y = in->yoff - 1;

		if (x + out->w > 255)
		{
			x = 0;
			y += rowHeight + 1;
			rowHeight = 0;
		}

		good = good && y + out->h <= 255;
		out->u = x;
		out->v = y;

		x += out->w + 1;
		if (rowHeight < out->h)
			rowHeight = out->h;
	}

	font->texHeight = (y + rowHeight + 1 + 7) & ~7;

	u_char* atlas = good ? (u_char*)malloc(ATLAS_W * font->texHeight * GRID * 4) : NULL;

	if (atlas)
	{
		// White, and transparent
		for (int i = 0; i < ATLAS_W * font->texHeight * GRID; i++)
			atlas[i * 4] = atlas[i * 4 + 1] = atlas[i * 4 + 2] = 255, atlas[i * 4 + 3] = 0;

		for (int i = 0; i < 256 - HQFONT_FIRST; i++)
		{
			const OUT_FN2INFO* in = &info[i];
			const HQGLYPH* out = &font->glyphs[HQFONT_FIRST + i];

			// The renderer adds half a unit to u and v, as with OpenGL
			for (int row = 0; row < in->y1 - in->y0; row++)
				for (int col = 0; col < in->x1 - in->x0; col++)
					atlas[((out->v * GRID + GRID / 2 + 1 + row) * ATLAS_W + out->u * GRID + GRID / 2 + 1 + col) * 4 + 3] =
						data[((in->y0 + row) * width + in->x0 + col) * 4 + 3];
		}

		font->texture = GR_CreateRGBATexture(ATLAS_W, font->texHeight * GRID, atlas);
		free(atlas);
	}

	free(data);

	// The menus' font has no apostrophe: its comma, raised
	HQGLYPH* comma = &font->glyphs[','];
	HQGLYPH* quote = &font->glyphs['\''];

	if (quote->w == 0 && comma->w != 0)
	{
		*quote = *comma;
		quote->y = font->glyphs['I'].y;
	}
}

float HQFontAdvance(const HQFONT* font, u_char chr)
{
	return font->glyphs[chr].advance;
}

bool HQFontQuad(const HQFONT* font, u_char chr, float x, float y, float scaleX, float scaleY, POLY_FT4* poly)
{
	const HQGLYPH* glyph = &font->glyphs[chr];

	if (glyph->w == 0)
		return false;

	setPolyFT4(poly);
	setSemiTrans(poly, 1);
	setUVWH(poly, glyph->u, glyph->v, glyph->w, glyph->h);
	setXYWH(poly, x + glyph->x * scaleX, y + glyph->y * scaleY, glyph->w * GRID * scaleX, glyph->h * GRID * scaleY);
	poly->clut = 0;
	poly->tpage = 0;

	return true;
}
