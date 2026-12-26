/* The game's movies, played from the disc's own .STR files (extract_disc.py).
 * The game's side of it, text and skipping are as in REDRIVER2's VideoPlayer.cpp.
 *
 * All on the game's thread: files are read a second or so ahead, the sound goes
 * to the mixer at once, and pictures wait, still packed, until the sound that has
 * been played reaches them. Late ones are dropped, each picture being whole. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "driver2.h"
#include "C/fmvplay.h"
#include "C/pad.h"
#include "C/system.h"
#include "C/E3stuff.h"
#include "../utils/video_source/VideoText.h"
#include "PsyX/PsyX_globals.h"
#include "PsyX/PsyX_public.h"
#include "PsyX/PsyX_render.h"
#include "../render/render.h"
#include "../audio/audio.h"
#include "str.h"

extern "C" int PsyX_Sys_GetVBlankCount();

enum { QUEUE = 40, BATCH = 32, SOUND_EVERY = 16 };	/* pictures; sectors read at once; sectors */

struct Picture { int frame, bytes, width, height; unsigned char data[STR_MAX_SECTORS * STR_PAYLOAD]; };

struct Movie
{
	FILE* file;
	unsigned char sectors[BATCH][STR_SECTOR], rgba[STR_MAX_W * STR_MAX_H * 4];
	Picture queue[QUEUE];
	int first, count;		/* pictures ready; the one after them is being put together */
	int chunks;				/* it has so far */
	int position, history[4];
	int vblank, stuck;		/* see clock_frames() */
	unsigned heard, ahead;
};

static unsigned microseconds()
{
	timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (unsigned)(now.tv_sec * 1000000ull + now.tv_nsec / 1000);
}

static void take_sector(Movie* m, const unsigned char* sector)
{
	const StrSector s = Str_Parse(sector);
	if (m->position++ % SOUND_EVERY == SOUND_EVERY - 1)
	{
		/* The sound's place in the file is its time: silence where there's none. */
		static short sound[XA_FRAMES * 2];
		const bool some = s.kind == StrSector::AUDIO && s.rate == MOVIE_RATE;
		if (some) Xa_Decode(s.data, sound, m->history);
		Spu_MovieWrite(some ? sound : 0, XA_FRAMES);
	}
	if (s.kind != StrSector::VIDEO) return;
	Picture& p = m->queue[(m->first + m->count) % QUEUE];
	if (s.chunk != m->chunks || (s.chunk && s.frame != p.frame)) { m->chunks = 0; if (s.chunk) return; }
	p.frame = s.frame; p.bytes = s.bytes; p.width = s.width; p.height = s.height;
	memcpy(p.data + s.chunk * STR_PAYLOAD, s.data, STR_PAYLOAD);
	m->chunks = s.chunk + 1;
	if (m->chunks == s.chunks) { m->chunks = 0; m->count++; }
}

/* One batch, if there's room for the pictures it may hold. False if nothing was read. */
static bool read_more(Movie* m)
{
	if (!m->file || m->count + BATCH / 4 >= QUEUE) return false;
	const int n = fread(m->sectors, STR_SECTOR, BATCH, m->file);
	for (int i = 0; i < n; i++) take_sector(m, m->sectors[i]);
	if (n == BATCH) return true;
	fclose(m->file); m->file = 0;
	Spu_MovieEnd();
	return n > 0;
}

/* The time, in frames of sound played. By the vblanks if the sound hasn't moved for
 * half a second, though it could: a console without sound. */
static unsigned clock_frames(Movie* m)
{
	const unsigned heard = Spu_MoviePlayed();
	const int vblank = PsyX_Sys_GetVBlankCount(), passed = vblank - m->vblank;
	m->vblank = vblank;
	if (heard != m->heard || (!m->count && m->file)) m->stuck = 0;
	else if ((m->stuck += passed) > VBLANKS_PER_SECOND / 2) m->ahead += passed * MOVIE_RATE / VBLANKS_PER_SECOND;
	m->heard = heard;
	return heard + m->ahead;
}

static void show(const Movie* m, const Picture& p, bool credits)
{
	PsyX_BeginScene();
	GR_Clear(0, 0, 0, 0, 0, 0, 0);
	Render_Movie(m->rgba, p.width, p.height);
	DisplaySubtitles(p.frame - 1);
	if (credits) DisplayCredits(p.frame - 1);
	PsyX_EndScene();
}

static void play(const RENDER_ARG* arg, bool subtitles)
{
	char name[250];
	const int number = arg->render;
	sprintf(name, "%sFMV\\%d\\RENDER%d.STR", gDataFolder, number / 10, number);
	FS_FixPathSlashes(name);
	Movie* m = (Movie*)calloc(1, sizeof(Movie));
	if (m) m->file = fopen(name, "rb");
	if (!m || !m->file)
	{
		PsyX_Log_Warning("[movie] %d: %s\n", number, m ? "no file" : "no memory");
		free(m);
		return;
	}
	setvbuf(m->file, 0, _IONBF, 0);		/* batches go straight to their place */

	sprintf(name, "FMV\\%d\\RENDER%d.SBN", number / 10, number);
	InitSubtitles(subtitles ? name : 0);
	if (arg->credits)
	{
		sprintf(name, "%sDATA\\CREDITS.ENG", gDataFolder);
		FS_FixPathSlashes(name);
		InitCredits(name);
	}

	extern int master_volume;	/* sound.c: 16384 for 1 */
	const int gain = master_volume < 0 ? 0 : master_volume > 16384 ? 4096 : master_volume / 4;
	Spu_MovieOpen(gain);
	while (read_more(m)) {}
	const int rate = m->count ? Str_Rate(m->queue[(m->first + m->count - 1) % QUEUE].frame, m->position) : 25;
	m->vblank = PsyX_Sys_GetVBlankCount();
	Spu_MoviePlay();
	ReadControllers();			/* a button already down doesn't skip */

	/* The game counts in its own version's pictures; a second language's may be of the other. */
	const int recap = arg->recap * rate / PAL_OR_NTSC(25, 30);
	int shown = 0, dropped = 0, damaged = 0, last = 0, fade = 255;
	unsigned longest = 0, longestRead = 0;
	unsigned long long total = 0;
	for (;;)
	{
		unsigned from = microseconds(), taken;
		if (read_more(m) && (taken = microseconds() - from) > longestRead) longestRead = taken;

		const int due = clock_frames(m) / (MOVIE_RATE / rate) + 1;
		if (!m->count)
		{
			if (!m->file && due > last) break;
			continue;
		}
		while (m->count > 1 && m->queue[(m->first + 1) % QUEUE].frame <= due)
		{
			m->first = (m->first + 1) % QUEUE; m->count--; dropped++;
		}
		const Picture& p = m->queue[m->first];
		if (p.frame > due) continue;
		if (recap && p.frame > recap) break;
		from = microseconds();
		if (!Str_Decode(p.data, p.bytes, p.width, p.height, m->rgba)) damaged++;
		taken = microseconds() - from;
		total += taken;
		if (taken > longest) longest = taken;
		show(m, p, arg->credits != 0);
		shown++; last = p.frame;
		m->first = (m->first + 1) % QUEUE; m->count--;

		ReadControllers();
		if (fade == 255 && Pads[0].mapnew > 0) fade = 254;
		if (fade == 255) continue;
		fade -= 25;
		if (fade < 0) break;
		Spu_MovieGain(gain * fade / 255);
	}
	Spu_MovieClose();
	PsyX_Log_Info("[movie] %d: %d pictures shown, %d a second, %d dropped, %d damaged; decoding %u us, at most %u; reading at most %u us%s\n",
		number, shown, rate, dropped, damaged, shown ? (unsigned)(total / shown) : 0, longest, longestRead, m->ahead ? "; no sound" : "");
	if (m->file) fclose(m->file);
	free(m);
	FreeCredits();
}

int FMV_main(RENDER_ARGS* args)
{
	DISPENV disp;
	DRAWENV draw;

	SpuInit();
	InitFMVFont();

	SetupDefDrawEnv(&draw, 0, 0, 512, 256);
	SetupDefDispEnv(&disp, 0, 0, 512, 256);
	draw.dfe = 1;
	draw.clip.x = -512; draw.clip.w = 1200;
	draw.clip.y = -1; draw.clip.h = 512;
	disp.isinter = 0;
	disp.disp.h = SCREEN_H;		/* where the subtitles of each version are made for */
	PutDrawEnv(&draw);
	PutDispEnv(&disp);

	for (int i = 0; i < args->nRenders; i++) play(&args->Args[i], args->subtitle != 0);

	RECT16 rect = { 0, 0, 512, 256 };
	ClearImage(&rect, 0, 0, 0);
	PsyX_BeginScene();
	GR_Clear(0, 0, 0, 0, 0, 0, 0);
	PsyX_EndScene();
	return 0;
}
