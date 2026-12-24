/* Sound for every build of the port: PsyCross's SPU and the few OpenAL calls
 * the cutscenes' voices make, mixed in software. */
#pragma once

enum { SPU_RATE = 44100, OUTPUT_RATE = 48000 };

/* The next frames, stereo: what the PS1 would play. */
void Spu_Render(short* out, int frames);
/* The same sound at 48 kHz, -1 to 1, for one thread to call. */
void Spu_Render48(float* left, float* right, int frames);
