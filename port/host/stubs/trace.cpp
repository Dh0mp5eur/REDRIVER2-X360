/* One line per drawn frame: primitives, VRAM uploads and simulation state.
 * HOST_TRACE=file   output; HOST_FRAMES=n  stop after n frames
 * HOST_DUMP=n       also list every primitive of frame n
 * HOST_PAD=seed     scripted pad: pseudo-random driving; from 100, also Start (pause)
 *                   and Select (map)
 * HOST_KEYS="300:40 420:4000"  presses these buttons, in hexadecimal (see trace_pad),
 *                   10000 20000 40000 80000: left stick up, right, down, left;
 *                   for 4 vblanks from each vblank given; needs HOST_PAD, whose own
 *                   buttons it replaces
 * At the end, the replay, game and config saves go to <file>.{replay,game,config}. */
#include "driver2.h"
#include "C/camera.h"
#include "C/cars.h"
#include "C/glaunch.h"
#include "C/loadsave.h"
#include "C/mission.h"
#include "C/main.h"
#include "C/players.h"
#include "C/replays.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "trace.h"

unsigned g_traceHash = TRACE_HASH_INIT;
int g_tracePrims, g_traceDumping;
static FILE* s_out;
static const char* s_name;
static int s_frame, s_frames, s_dump = -1, s_pad;

static int env_int(const char* name, int def) { const char* v = getenv(name); return v ? atoi(v) : def; }

void trace_print(const char* fmt, ...)
{
	va_list ap;
	if (!s_out) return;
	va_start(ap, fmt); vfprintf(s_out, fmt, ap); va_end(ap);
}

void trace_init()
{
	s_name = getenv("HOST_TRACE");
	if (s_name) s_out = fopen(s_name, "w");
	s_frames = env_int("HOST_FRAMES", 0);
	s_dump = env_int("HOST_DUMP", -1);
	s_pad = env_int("HOST_PAD", 0);
	g_traceDumping = s_dump == 0;
}

unsigned trace_pad(int vblank)
{
	/* PSX order: L2 R2 L1 R1 tri circ cross sq, sel L3 R3 start up right down left */
	enum { CROSS = 0x40, SQUARE = 0x80, CIRCLE = 0x20, TRIANGLE = 0x10, UP = 0x1000, RIGHT = 0x2000, DOWN = 0x4000, LEFT = 0x8000, SELECT = 0x100, START = 0x800 };
	if (!s_pad) return 0;
	if (const char* p = getenv("HOST_KEYS"))
	{
		for (char* end; *p; p = end)
		{
			long at = strtol(p, &end, 10);
			if (end == p || *end != ':') break;
			unsigned keys = strtoul(end + 1, &end, 16);
			if (vblank >= at && vblank < at + 4) return keys;
		}
		return 0;
	}
	unsigned r = (vblank / 48 + 1) * 2654435761u ^ (unsigned)s_pad * 40503u;
	r ^= r >> 15; r *= 2246822519u; r ^= r >> 13;
	unsigned b = (r & 15) < 11 ? CROSS : (r & 15) < 14 ? SQUARE : 0;
	if ((r >> 4 & 7) < 2) b |= LEFT; else if ((r >> 4 & 7) < 4) b |= RIGHT;
	if ((r >> 7 & 15) == 0) b |= TRIANGLE;
	if ((r >> 11 & 15) == 0) b |= CIRCLE;
	if ((r >> 15 & 15) == 0) b |= DOWN;
	if (s_pad >= 100 && (r >> 19 & 7) == 0) b = SELECT;
	if (s_pad >= 100 && (r >> 19 & 7) == 1) b = START;
	return b;
}

static unsigned hash_int(unsigned h, int v)
{
	for (int i = 0; i < 4; i++) h = (h ^ (v >> i * 8 & 255)) * TRACE_HASH_MUL;
	return h;
}

/* Saves, loads the result back and saves again. */
static void save(const char* ext, int (*fn)(char*), int (*load)(char*))
{
	static char buffer[0x80000];
	char name[512];
	memset(buffer, 0, sizeof(buffer));
	int size = fn(buffer);
	if (load)
	{
		int ok = load(buffer);
		if (!ok) printf("[host] cannot load the %s back\n", ext);
		memset(buffer, 0, sizeof(buffer));
		size = fn(buffer);
	}
	snprintf(name, sizeof(name), "%s.%s", s_name, ext);
	FILE* f = fopen(name, "wb");
	if (f) { fwrite(buffer, 1, size, f); fclose(f); }
}

void trace_frame()
{
	if (s_out)
	{
		unsigned h = TRACE_HASH_INIT;
		int cars = 0;
		for (int i = 0; i < MAX_CARS; i++)
		{
			CAR_DATA* cp = &car_data[i];
			if (cp->controlType == 0) continue;
			unsigned c = TRACE_HASH_INIT;
			for (int j = 0; j < 3; j++) c = hash_int(c, cp->hd.where.t[j]);
			for (int j = 0; j < 3; j++) c = hash_int(c, cp->st.n.fposition[j]);
			for (int j = 0; j < 4; j++) c = hash_int(c, cp->st.n.orientation[j]);
			for (int j = 0; j < 3; j++) c = hash_int(c, cp->st.n.linearVelocity[j]);
			for (int j = 0; j < 3; j++) c = hash_int(c, cp->st.n.angularVelocity[j]);
			c = hash_int(c, cp->controlType); c = hash_int(c, cp->ap.model); c = hash_int(c, cp->totalDamage);
			if (g_traceDumping) trace_print("car %d type %d model %d at %d %d %d hash %08x\n", i, cp->controlType,
				cp->ap.model, cp->hd.where.t[0], cp->hd.where.t[1], cp->hd.where.t[2], c);
			h = hash_int(h, c); cars++;
		}
		trace_print("%d cnt %d cam %d %d %d player %d %d %d cars %d %08x prims %d %08x vram %08x sound %08x\n", s_frame, CameraCnt,
			camera_position.vx, camera_position.vy, camera_position.vz, player[0].pos[0], player[0].pos[1], player[0].pos[2],
			cars, h, g_tracePrims, g_traceHash, g_traceVRAM, g_traceSound);
	}
	g_tracePrims = 0;
	g_traceHash = TRACE_HASH_INIT;
	s_frame++;
	g_traceDumping = s_frame == s_dump;
	if (s_frames && s_frame >= s_frames)
	{
		if (s_out)
		{
			/* Not while playing a replay: PlayerWayRecordPtr has moved on, so camera data would be saved as waypoints. */
			if (ReplayParameterPtr && !gLoadedReplay) save("replay", SaveReplayToBuffer, 0);
			save("game", (int (*)(char*))SaveGameData, (int (*)(char*))LoadGameData);
			save("config", (int (*)(char*))SaveConfigData, (int (*)(char*))LoadConfigData);
			fclose(s_out);
		}
		printf("[host] %d frames done\n", s_frame);
		fflush(stdout);
		_Exit(0);
	}
}
