/* What the system layers call in render_vk.cpp, beside PsyX_render.h's GR_*. */
#pragma once
int Render_Init();
/* Shows the scene's picture; 0 if no scene was begun. */
extern "C" int Render_EndScene();
