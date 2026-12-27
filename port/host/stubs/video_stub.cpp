/* Headless renderer: LIBGPU stays real, nothing is rasterised. VRAM uploads are
 * kept and every primitive is hashed, to compare little- and big-endian runs. */
#include "PsyX/PsyX_render.h"
#include "../gpu/PsyX_GPU.h"
#include "PsyX/PsyX_public.h"
#include <stdio.h>
#include <string.h>
#include "trace.h"
#include "../../render/render.h"

/* 1024x512 pixels, little-endian bytes on every host. */
static unsigned char s_vram[512][2048];
unsigned g_traceVRAM = TRACE_HASH_INIT;

#ifndef HOST_GPU
DISPENV currentDispEnv, activeDispEnv;
DRAWENV activeDrawEnv;
OT_TAG prim_terminator = { (uintptr_t)-1, 0 };
int g_GPUDisabledState = 0;
int g_splitIndex = 0;

void ClearSplits() { g_splitIndex = 0; }
void DrawAllSplits() {}

/* Fields to hash: b = byte, h = 16 bit value, . = unused byte. */
static int prim_layout(int code, char* out)
{
	const char* fixed = 0;
	int words = 0;

	if (code >= 0x20 && code < 0x40)
	{
		int n = code & 8 ? 4 : 3;
		out[0] = 0;
		for (int i = 0; i < n; i++)
		{
			if (i == 0) { strcat(out, "bbbb"); words++; }
			else if (code & 0x10) { strcat(out, "bbb."); words++; }
			strcat(out, "hh"); words++;
			if (code & 4) { strcat(out, i < 2 ? "bbh" : "bb.."); words++; }
		}
		return words;
	}

	switch (code & 0xFC)
	{
	case 0x40: fixed = "bbbbhhhh"; words = 3; break;
	case 0x48: fixed = "bbbbhhhhhh"; words = 5; break;
	case 0x4C: fixed = "bbbbhhhhhhhh"; words = 6; break;
	case 0x50: fixed = "bbbbhhbbb.hh"; words = 4; break;
	case 0x60: fixed = "bbbbhhhh"; words = 3; break;
	case 0x64: fixed = "bbbbhhbbhhh"; words = 4; break;
	case 0x68: case 0x70: case 0x78: fixed = "bbbbhh"; words = 2; break;
	case 0x74: case 0x7C: fixed = "bbbbhhbbh"; words = 3; break;
	}
	if (code == 0x01) { fixed = "bbbbbbbbhhbbbbhh"; words = 5; }
	if (code == 0xB1) { fixed = "bbbbbbbb"; words = 2; }
	if (code == 0xB2) { fixed = "bbbb"; words = 2; }
	if (fixed) strcpy(out, fixed);
	return words;
}

/* Returns the length in words, 0 if unknown. */
static int trace_prim(P_TAG* tag)
{
	char layout[64];
	unsigned char* p = &tag->pad0;
	int len = getlen(tag);

	g_tracePrims++;
	if ((tag->code & 0xF0) == 0xA0)
	{
		DR_LOAD* load = (DR_LOAD*)tag;
		LoadImage((RECT16*)&load->code[1], (u_long*)load->p);
		return len;
	}
	if ((tag->code & 0xF0) == 0xE0)
	{
		int n = 0;
		while (n < len && PRIM_WORD(((u_int*)p)[n])) n++;
		for (int i = 0; i < n * 4; i++) trace_byte(p[i]);
		trace_dump("%02x env %d words\n", tag->code, n);
		return n;
	}

	int words = prim_layout(tag->code, layout);
	if (!words)
	{
		trace_dump("%02x unknown, length %d\n", tag->code, len);
		trace_byte(tag->code);
		return 0;
	}
	if (tag->code == 0x01)
	{
		DR_MOVE* move = (DR_MOVE*)tag;
		RECT16* r = (RECT16*)&move->code[2];
		RECT16 rect = { r->x, r->y, ((short*)&move->code[4])[0], ((short*)&move->code[4])[1] };
		unsigned xy = PRIM_WORD(move->code[3]);
		MoveImage(&rect, xy & 0xFFFF, xy >> 16);
	}

	/* The game sets the texture page with empty triangles: other fields are stale. */
	POLY_FT3* ft3 = (POLY_FT3*)tag;
	if ((tag->code & 0xFC) == 0x24 && !memcmp(&ft3->x0, &ft3->x1, 4) && !memcmp(&ft3->x0, &ft3->x2, 4))
		strcpy(layout, "...bhh....hh..h");

	trace_dump("%02x", tag->code);
	for (const char* f = layout; *f; f++)
	{
		if (*f == 'h')
		{
			unsigned v = *(unsigned short*)p;
			trace_byte(v); trace_byte(v >> 8);
			trace_dump(" %04x", v);
			p += 2;
			continue;
		}
		if (*f == 'b') { trace_byte(*p); trace_dump(" %02x", *p); }
		p++;
	}
	trace_dump("\n");
	return words;
}

void ParsePrimitivesLinkedList(u_long* list, int single)
{
	if (!list) return;
	if (single) { trace_prim((P_TAG*)list); return; }

	for (uintptr_t tag = (uintptr_t)list;; tag = (uintptr_t)nextPrim(tag))
	{
		int len = getlen(tag);
		uintptr_t end = tag + (len + P_LEN) * sizeof(u_int);
		for (uintptr_t p = tag; len > 0 && p < end;)
		{
			int words = trace_prim((P_TAG*)p);
			if (!words) break;
			p += (words + P_LEN) * sizeof(u_int);
		}
		if (isendprim(tag)) break;
	}
	trace_frame();
}

#else
/* HOST_GPU: PsyCross's own parser (PsyX_GPU.cpp); what it asks of the renderer is
 * hashed: vertices, and each draw with its state. See port/tests/gpu.sh. */
TextureID g_whiteTexture = 2, g_vramTexture = 1;
int g_windowWidth = 1280, g_windowHeight = 720, g_dbg_wireframeMode, g_dbg_texturelessMode;

static void trace_word(unsigned v) { for (int i = 0; i < 32; i += 8) trace_byte(v >> i); }
static void trace_float(float f) { unsigned v; memcpy(&v, &f, 4); trace_word(v); }
static void trace_rect(const RECT16* r) { trace_word(r->x); trace_word(r->y); trace_word(r->w); trace_word(r->h); }

extern "C" {
void GR_UpdateVertexBuffer(const GrVertex* v, int count)
{
	trace_dump("vertices %d\n", count);
	for (int n = 0; n < count; n++, v++)
	{
		const float f[8] = { v->x, v->y, v->page, v->clut, v->z, v->scr_h, v->ofsX, v->ofsY };
		for (int i = 0; i < 8; i++) trace_float(f[i]);
		for (const u_char* b = &v->u; b < (const u_char*)(v + 1); b++) trace_byte(*b);
		trace_dump("%d: %a %a page %a clut %a z %a %a ofs %a %a uv %d %d %d %d rgba %d %d %d %d tc %d %d\n", n, f[0], f[1], f[2], f[3],
			f[4], f[5], f[6], f[7], v->u, v->v, v->bright, v->dither, v->r, v->g, v->b, v->a, v->tcx, v->tcy);
	}
}
void GR_DrawTriangles(int start, int triangles)
{
	trace_word(start); trace_word(triangles); g_tracePrims += triangles;
	trace_dump("draw %d %d\n", start, triangles);
}
void GR_SetTexture(TextureID texture, TexFormat format) { trace_word(texture); trace_word(format); trace_dump("texture %d %d\n", (int)texture, (int)format); }
void GR_SetBlendMode(BlendMode mode) { trace_word(mode); trace_dump("blend %d\n", (int)mode); }
void GR_SetStencilMode(int mode) { trace_word(mode); }
void GR_SetupClipMode(const RECT16* r, int enable) { trace_rect(r); trace_word(enable); }
void GR_SetOffscreenState(const RECT16* r, int enable) { trace_rect(r); trace_word(enable); }
void GR_SetOverrideTextureSize(int, int) {}
void GR_PushDebugLabel(const char*) {}
void GR_PopDebugLabel() {}
}
#endif

static int clip(int x, int y, int* w, int* h)
{
	if (x < 0 || y < 0 || x >= 1024 || y >= 512) return 0;
	if (x + *w > 1024) *w = 1024 - x;
	if (y + *h > 512) *h = 512 - y;
	return *w > 0 && *h > 0;
}

static void vram_hash_rect(int x, int y, int w, int h)
{
	int rect[4] = { x, y, w, h };
	for (int i = 0; i < 4; i++) g_traceVRAM = (g_traceVRAM ^ rect[i]) * TRACE_HASH_MUL;
}

void Render_Movie(const unsigned char* rgba, int w, int h)
{
	for (int i = 0; i < w * h * 4; i++) trace_byte(rgba[i]);
	g_tracePrims++;
#ifndef HOST_GPU
	trace_frame();
#endif
}

extern "C" {
void GR_Clear(int, int, int, int, unsigned char, unsigned char, unsigned char) {}
void GR_ClearVRAM(int x, int y, int w, int h, unsigned char r, unsigned char g, unsigned char b)
{
	int c = r >> 3 | g >> 3 << 5 | b >> 3 << 10;
	if (!clip(x, y, &w, &h)) return;
	vram_hash_rect(x, y, w, h);
	g_traceVRAM = (g_traceVRAM ^ c) * TRACE_HASH_MUL;
	for (int j = 0; j < h; j++)
		for (int i = 0; i < w; i++) { s_vram[y + j][(x + i) * 2] = c; s_vram[y + j][(x + i) * 2 + 1] = c >> 8; }
}
void GR_CopyVRAM(unsigned short* src, int x, int y, int w, int h, int dx, int dy)
{
	int stride = w;
	if (!clip(dx, dy, &w, &h)) return;
	vram_hash_rect(dx, dy, w, h);
	if (!src)
	{
		vram_hash_rect(x, y, w, h);
		for (int j = 0; j < h; j++) memmove(&s_vram[dy + j][dx * 2], &s_vram[(y + j) & 511][x * 2], w * 2);
		return;
	}
	for (int j = 0; j < h; j++)
	{
		unsigned char* row = (unsigned char*)(src + (y + j) * stride + x);
		memcpy(&s_vram[dy + j][dx * 2], row, w * 2);
		for (int i = 0; i < w * 2; i++) g_traceVRAM = (g_traceVRAM ^ row[i]) * TRACE_HASH_MUL;
	}
}
void GR_ReadFramebufferDataToVRAM() {}
void GR_ReadVRAM(unsigned short* dst, int x, int y, int w, int h)
{
	int stride = w;
	memset(dst, 0, (size_t)w * h * 2);
	if (!clip(x, y, &w, &h)) return;
	for (int j = 0; j < h; j++) memcpy(dst + j * stride, &s_vram[y + j][x * 2], w * 2);
}
void GR_UpdateVRAM() {}
/* Names made from the pixels, for the trace to compare them. */
}
unsigned Render_SetPages(const unsigned short* words, int w, int h)
{
	unsigned hash = w * 65536 + h;
	for (int i = 0; i < w * h * 2; i++) hash = (hash ^ ((const unsigned char*)words)[i]) * 16777619u;
	return (hash & 0xffffff) | 16;
}
extern "C" {
TextureID GR_CreateRGBATexture(int w, int h, u_char* data)
{
	unsigned hash = w * 65536 + h;
	for (int i = 0; i < w * h * 4; i++) hash = (hash ^ data[i]) * 16777619u;
	return (hash & 0xffffff) | 16;
}
}


