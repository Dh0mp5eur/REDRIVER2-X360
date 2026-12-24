/* Checks port/audio/spu.cpp alone: a tone's pitch, level and loop, the envelope's
 * release, reverb dying away, and the 48 kHz output. Prints a hash of all the
 * samples, which run_tests.sh compares between little and big endian. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "psx/libspu.h"
#include "../audio/PsyX_SPUAL.h"
#include "audio/audio.h"

extern "C" void PsyX_Log_Info(const char*, ...) {}
extern "C" void PsyX_Log_Warning(const char*, ...) {}

static unsigned s_hash = 2166136261u;
static int s_failed;
static short s_out[44100 * 2];

static void check(const char* what, bool ok, double value)
{
	printf("%s: %s (%.3f)\n", what, ok ? "ok" : "FAILED", value);
	if (!ok) s_failed = 1;
}
static void render(int frames)
{
	Spu_Render(s_out, frames);
	for (int i = 0; i < frames * 2; i++) s_hash = (s_hash ^ (s_out[i] & 0xFFFF)) * 16777619u;
}
static int peak(int from, int to, int side)
{
	int most = 0;
	for (int i = from; i < to; i++) { const int v = s_out[i * 2 + side]; if (v > most) most = v; if (-v > most) most = -v; }
	return most;
}
static int rises(int from, int to)
{
	int n = 0;
	for (int i = from + 1; i < to; i++) n += s_out[i * 2 - 2] < 0 && s_out[i * 2] >= 0;
	return n;
}

int main()
{
	/* A sine of 28 samples a period, 2 blocks that loop: 1575 Hz at 44.1 kHz. */
	u_char data[32];
	for (int b = 0; b < 2; b++)
	{
		data[b * 16] = 0; data[b * 16 + 1] = b ? 3 : 4;	/* no filter, no shift */
		for (int i = 0; i < 14; i++)
		{
			const int lo = (int)lround(7 * sin(2 * M_PI * (i * 2) / 28)), hi = (int)lround(7 * sin(2 * M_PI * (i * 2 + 1) / 28));
			data[b * 16 + 2 + i] = (lo & 15) | (hi & 15) << 4;
		}
	}
	PsyX_SPUAL_InitAlloc(2, 0);
	const int at = PsyX_SPUAL_Alloc(sizeof(data));
	PsyX_SPUAL_SetTransferStartAddr(at);
	PsyX_SPUAL_Write(data, sizeof(data));

	SpuVoiceAttr a;
	memset(&a, 0, sizeof(a));
	a.voice = 1; a.addr = at; a.pitch = 4096; a.volume.left = 0x3FFF; a.volume.right = 0x1FFF; a.ar = 35; a.rr = 6;
	PsyX_SPUAL_SetVoiceAttr(&a);
	PsyX_SPUAL_SetKey(1, 1);
	render(44100);
	check("pitch, Hz", abs(rises(2000, 44100) - 1503) <= 1, rises(2000, 44100));
	check("left level", peak(2000, 44100, 0) > 26000 && peak(2000, 44100, 0) < 29500, peak(2000, 44100, 0));
	check("right is half", abs(peak(2000, 44100, 1) * 2 - peak(2000, 44100, 0)) < 20, peak(2000, 44100, 1));
	check("attack is gradual", peak(0, 100, 0) < 4000, peak(0, 100, 0));
	check("on", PsyX_SPUAL_GetKeyStatus(1) == SPU_ON, 1);

	/* 48 kHz: the same tone, with no jump beyond the sine's own steepest slope. */
	static float l[48000], r[48000];
	for (int i = 0; i < 48000; i += 256) Spu_Render48(l + i, r + i, i + 256 > 48000 ? 48000 - i : 256);
	int up = 0; float jump = 0;
	for (int i = 2000; i < 48000; i++)
	{
		up += l[i - 1] < 0 && l[i] >= 0;
		if (fabsf(l[i] - l[i - 1]) > jump) jump = fabsf(l[i] - l[i - 1]);
	}
	check("48 kHz pitch", abs(up - 1509) <= 1, up);
	check("48 kHz has no clicks", jump < 0.25f, jump);

	/* Quieter: a full tone and its reverb pass 16 bits, as on the PSX. */
	a.mask = SPU_VOICE_VOLL | SPU_VOICE_VOLR; a.volume.left = a.volume.right = 0x1000;
	PsyX_SPUAL_SetVoiceAttr(&a);
	PsyX_SPUAL_SetReverb(1); PsyX_SPUAL_SetReverbVoice(1, 1);
	render(22050);
	check("reverb doesn't blow up", peak(0, 22050, 0) < 16000, peak(0, 22050, 0));
	PsyX_SPUAL_SetKey(0, 1);
	check("off at once", PsyX_SPUAL_GetKeyStatus(1) == SPU_OFF, 0);
	render(44100);
	const int tail = peak(200, 4000, 0);
	check("reverb is heard after", tail > 200, tail);
	render(44100);
	check("then dies away", peak(43000, 44100, 0) < 4, peak(43000, 44100, 0));

	/* Pitch 0 holds a voice: silent, still on. */
	PsyX_SPUAL_SetReverb(0); PsyX_SPUAL_SetKey(1, 1);
	a.mask = SPU_VOICE_PITCH; a.pitch = 0;
	PsyX_SPUAL_SetVoiceAttr(&a);
	render(1000);
	check("held: silent and on", peak(0, 1000, 0) == 0 && PsyX_SPUAL_GetKeyStatus(1) == SPU_ON, peak(0, 1000, 0));
	printf("hash %08x\n", s_hash);
	return s_failed;
}
