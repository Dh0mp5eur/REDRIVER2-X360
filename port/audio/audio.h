/* Sound for every build of the port: PsyCross's SPU and the few OpenAL calls
 * the cutscenes' voices make, mixed in software. */
#pragma once

enum { SPU_RATE = 44100, OUTPUT_RATE = 48000 };

/* The next frames, stereo: what the PS1 would play. */
void Spu_Render(short* out, int frames);
/* The same sound at 48 kHz, -1 to 1, for one thread to call. */
void Spu_Render48(float* left, float* right, int frames);

/* A movie's sound, stereo at MOVIE_RATE, beside the SPU's. Written ahead; it waits
 * when it has nothing left, until Spu_MovieEnd. gain: 4096 for 1. */
enum { MOVIE_RATE = 18900 };
void Spu_MovieOpen(int gain);				/* stopped */
void Spu_MovieWrite(const short* in, int frames);	/* in: 0 for silence */
void Spu_MoviePlay();
void Spu_MovieEnd();						/* all is written: silence follows */
void Spu_MovieGain(int gain);
unsigned Spu_MoviePlayed();					/* frames, the picture's clock */
void Spu_MovieClose();
