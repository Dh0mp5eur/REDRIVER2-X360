/* Headless renderer: LIBGPU stays real, nothing is rasterised. */
#include "PsyX/PsyX_render.h"
#include "../gpu/PsyX_GPU.h"
#include "PsyX/PsyX_public.h"
#include <string.h>

DISPENV currentDispEnv, activeDispEnv;
DRAWENV activeDrawEnv;
OT_TAG prim_terminator = { (uintptr_t)-1, 0 };
int g_GPUDisabledState = 0;
int g_splitIndex = 0;

void ClearSplits() { g_splitIndex = 0; }
void DrawAllSplits() {}
void ParsePrimitivesLinkedList(u_long*, int) {}

extern "C" {
void GR_Clear(int, int, int, int, unsigned char, unsigned char, unsigned char) {}
void GR_ClearVRAM(int, int, int, int, unsigned char, unsigned char, unsigned char) {}
void GR_CopyVRAM(unsigned short*, int, int, int, int, int, int) {}
void GR_ReadFramebufferDataToVRAM() {}
void GR_ReadVRAM(unsigned short* dst, int, int, int w, int h) { memset(dst, 0, (size_t)w * h * 2); }
void GR_UpdateVRAM() {}
TextureID GR_CreateRGBATexture(int, int, u_char*) { return 1; }
}

void FMV_main(struct RENDER_ARGS*) {}
