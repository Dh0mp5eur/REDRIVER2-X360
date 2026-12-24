/* PsyCross's system layer (PsyX_*) and the few SDL calls the game makes, on
 * xSDK. The Xbox 360's counterpart of port/host/stubs/system_stub.cpp. */
#include <dirent.h>
#include <glob.h>
#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <xsdk/audio.h>
#include <xsdk/kernel.h>
#include <xsdk/log.h>
#include <xsdk/system.h>
#include <xsdk/thread.h>

#include "psx/types.h"
#include "psx/libgte.h"
#include "psx/libgpu.h"
#include "psx/libpad.h"
#include "psx/libetc.h"
#include "PsyX/PsyX_public.h"
#include "PsyX/PsyX_globals.h"
#include "../pad/PsyX_pad.h"
#include "../PsyX_main.h"
#include "SDL.h"
#include "../render/render.h"
#include "../audio/audio.h"

PsyXKeyboardMapping g_cfg_keyboardMapping;
int g_cfg_controllerToSlotMapping[2] = { -1, -1 };
GameOnTextInputHandler g_cfg_gameOnTextInput;
int g_cfg_swapInterval = 1;
GameDebugKeysHandlerFunc g_dbg_gameDebugKeys;
GameDebugMouseHandlerFunc g_dbg_gameDebugMouse;
int g_vmode = -1;

/* --------------------------------------------------------------------- log */

static void log_text(const char* fmt, va_list ap)
{
	char text[1024];
	int n = vsnprintf(text, sizeof(text), fmt, ap);
	if (n < 0) return;
	xsdk_log_write_bytes(text, n < (int)sizeof(text) ? n : sizeof(text) - 1);
}
#define LOGGER(name) \
	void name(const char* fmt, ...) { va_list ap; va_start(ap, fmt); log_text(fmt, ap); va_end(ap); }

extern "C" {
LOGGER(PsyX_Log)
LOGGER(PsyX_Log_Info)
LOGGER(PsyX_Log_Warning)
LOGGER(PsyX_Log_Error)
LOGGER(PsyX_Log_Success)
}

int SDL_ShowSimpleMessageBox(Uint32, const char* title, const char* message, SDL_Window*)
{
	xsdk_log_write("[message] %s: %s", title, message);
	return 0;
}
const char* SDL_GetError(void) { return ""; }

/* ------------------------------------------------------------------ faults */

/* Without a handler the log just stops at a crash. From ctr360's
 * native_xsdk_fault.c (GPL-3.0), which has the details; the addresses it logs
 * are build-xbox360/default's: port/xbox360/where.sh names them. */
static volatile uint32_t s_inFault;
static uint32_t read32(uint32_t address) { return *(volatile const uint32_t*)(uintptr_t)address; }

static int32_t fault_handler(uint32_t first, uint32_t, uint32_t, uint32_t)
{
	const uint32_t record = read32(first), context = read32(first + 4), code = read32(record), params = read32(record + 16);
	const uint32_t iar = read32(context + 8), lr = read32(context + 12);
	const bool cpu = code == 0xC0000005u || code == 0xC000001Du || code == 0xC0000096u || code == 0x80000002u || code == 0x80000001u ||
		code == 0xC00000FDu || (code >= 0xC000008Cu && code <= 0xC0000095u);
	/* The kernel's and XAM's own are theirs. */
	if (!cpu || (iar >= 0x80000000u && iar < 0x82000000u)) return 0;
	if (__atomic_exchange_n(&s_inFault, 1u, __ATOMIC_ACQUIRE)) return 0;

	xsdk_log_write("[fault] code %08X at %08X, lr %08X, %s %08X, hardware thread %u", (unsigned)code, (unsigned)iar, (unsigned)lr,
		params > 1 && read32(record + 20) ? "writing" : "reading", (unsigned)(params > 1 ? read32(record + 24) : 0),
		(unsigned)xsdk_thread_hardware_thread());
	for (int r = 0; r < 32; r += 8)
	{
		unsigned g[8];
		for (int i = 0; i < 8; i++) g[i] = read32(context + 0x18 + 8 * (r + i) + 4);
		xsdk_log_write("[fault] r%-2d %08X %08X %08X %08X %08X %08X %08X %08X", r, g[0], g[1], g[2], g[3], g[4], g[5], g[6], g[7]);
	}
	uint32_t frame = read32(context + 0x18 + 8 + 4);
	for (int i = 0; i < 16 && frame >= 0x00070000u && frame < 0x7FFF0000u && !(frame & 3); i++)
	{
		const uint32_t next = read32(frame);
		if (next <= frame || next - frame > 0x100000u || next >= 0x7FFF0000u) break;
		xsdk_log_write("[fault] called from %08X", (unsigned)read32(next + 4));
		frame = next;
	}
	xsdk_log_close();
	XamLoaderTerminateTitle();
	return 0;
}

static void install_fault_handler()
{
	HANDLE kernel = 0;
	void* set = 0;
	if (XexGetModuleHandle("xboxkrnl.exe", &kernel) != 0 || XexGetProcedureAddress(kernel, 0x36D, &set) < 0 || !set)
	{
		xsdk_log_write("[fault] no handler: a crash will leave no trace");
		return;
	}
	const uint32_t handler = (uint32_t)(uintptr_t)fault_handler;
	((uint32_t(*)(uint32_t, uint32_t))set)(handler, handler);
}

/* -------------------------------------------------------------------- time */

extern "C" void (*vsync_callback)(void);
static volatile int s_vblanks;
static volatile bool s_stopVblanks;

static uint64_t nanoseconds()
{
	timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return now.tv_sec * 1000000000ull + now.tv_nsec;
}

static unsigned microseconds() { return (unsigned)(nanoseconds() / 1000); }

static void update_motors();

/* The console's vertical blanks at the game's rate, 50 or 60 a second, whatever
 * the TV's: a thread, as in PsyCross. Its period adds up exactly, so that the
 * millisecond a sleep may take too much doesn't slow the game. */
static uint32_t vblank_thread(void*)
{
	uint64_t next = nanoseconds();
	while (!s_stopVblanks)
	{
		const uint64_t period = g_vmode == MODE_NTSC ? 1000000000ull / 60 : 1000000000ull / 50, now = nanoseconds();
		update_motors();
		if (now < next) { xsdk_thread_sleep(1); continue; }
		if (now - next > 200000000ull) next = now;	/* held up, by the Guide for one: no catching up */
		next += period;
		if (vsync_callback) vsync_callback();
		s_vblanks = s_vblanks + 1;
	}
	return 0;
}

extern "C" {

int PsyX_Sys_SetVMode(int mode) { const int old = g_vmode; g_vmode = mode; return old; }

int PsyX_Sys_GetVBlankCount()
{
	/* The game waits by asking again and again: let go of the core now and then. */
	static int last, asked, polls;
	static unsigned since;
	const int now = s_vblanks;
	if (now != last)
	{
		if (polls > 8) Render_idleUS += microseconds() - since;
		last = now; asked = polls = 0;
	}
	else
	{
		if (++polls == 8) since = microseconds();
		if (++asked > 64) { xsdk_thread_sleep(1); asked = 0; }
	}
	return s_vblanks;
}

void PsyX_WaitForTimestep(int count)
{
	static int last;
	const unsigned from = microseconds();
	while (s_vblanks - last < count) xsdk_thread_sleep(1);
	Render_idleUS += microseconds() - from;
	last = s_vblanks;
}

}

/* ------------------------------------------------------------------- sound */

/* Mixes ahead of the console, which takes 256 samples at a time. */
static uint32_t sound_thread(void*)
{
	enum { REPORT = 60 * XSDK_AUDIO_RATE_HZ / XSDK_AUDIO_FRAME_SAMPLES };	/* a minute */
	uint64_t longest = 0, total = 0;
	unsigned frames = 0, silent = 0;
	for (;;)
	{
		float* frame;
		const NTSTATUS status = xsdk_audio_next_frame(1000, &frame);
		if (status == STATUS_IO_TIMEOUT) continue;
		if (status != STATUS_SUCCESS) return 0;
		const uint64_t start = nanoseconds();
		Spu_Render48(frame + XSDK_AUDIO_FRONT_LEFT * XSDK_AUDIO_FRAME_SAMPLES, frame + XSDK_AUDIO_FRONT_RIGHT * XSDK_AUDIO_FRAME_SAMPLES,
			XSDK_AUDIO_FRAME_SAMPLES);
		memset(frame + 2 * XSDK_AUDIO_FRAME_SAMPLES, 0, (XSDK_AUDIO_CHANNELS - 2) * XSDK_AUDIO_FRAME_SAMPLES * sizeof(float));
		const uint64_t taken = nanoseconds() - start;
		xsdk_audio_queue_frame();

		total += taken;
		if (taken > longest) longest = taken;
		if (++frames < REPORT) continue;
		XsdkAudioStats stats;
		xsdk_audio_stats(&stats);
		xsdk_log_write("[sound] a minute: %u gaps, mixing %u us of 5333, at most %u", (unsigned)(stats.silent - silent),
			(unsigned)(total / frames / 1000), (unsigned)(longest / 1000));
		silent = stats.silent; frames = 0; total = longest = 0;
	}
}

static void start_sound()
{
	HANDLE thread;
	NTSTATUS status = xsdk_audio_open(0);
	/* The core of the vblank thread, its other half: the game's own and the audio driver's are left alone. */
	if (NT_SUCCESS(status)) status = xsdk_thread_create_on(&thread, 64 * 1024, sound_thread, 0, 3);
	if (!NT_SUCCESS(status)) xsdk_log_write("[sound] none: 0x%08X", (unsigned)status);
}

extern "C" {

/* ------------------------------------------------------------------- start */

void PsyX_Initialise(char*, int, int, int)
{
	install_fault_handler();
	xsdk_log_write("redriver2-360, built " __DATE__ " " __TIME__ ", console language %u", (unsigned)xsdk_system_language());
	Render_Init();
	HANDLE thread;
	if (!NT_SUCCESS(xsdk_thread_create_on(&thread, 256 * 1024, vblank_thread, 0, 2)))
	{
		xsdk_log_write("no vblank thread");
		exit(1);
	}
	xsdk_thread_set_priority(thread, 8, 0);
	start_sound();
	setenv("HOME", "game:", 1);	/* saves: game:/Save, loadsave.c */
}

void PsyX_Shutdown(void)
{
	s_stopVblanks = true;
	xsdk_thread_sleep(5);	/* it may be setting the motors */
	const INPUT_VIBRATION still = { 0, 0 };
	for (int i = 0; i < 4; i++) XamInputSetState(i, 0, &still);
	xsdk_audio_close();
}
void PsyX_EndScene(void) { Render_EndScene(); }
void PsyX_GetScreenSize(int* w, int* h) { *w = g_windowWidth; *h = g_windowHeight; }
void PsyX_SetCursorPosition(int, int) {}
void PsyX_SetCursorRelative(int) {}
void PsyX_EnableSwapInterval(int) {}
void PsyX_SetSwapInterval(int) {}

/* gUserLanguage for the console's language; English for one the game lacks. */
int Xenon_GameLanguage()
{
	switch (xsdk_system_language())
	{
	case XSDK_LANGUAGE_ITALIAN: return 1;
	case XSDK_LANGUAGE_GERMAN: return 2;
	case XSDK_LANGUAGE_FRENCH: return 3;
	case XSDK_LANGUAGE_SPANISH: return 4;
	default: return 0;
	}
}

/* --------------------------------------------------------------------- pad */

/* config.ini's names, SDL's, in SDL's order; the masks are the 360's. */
static const struct { const char* name; unsigned mask; } s_buttons[] = {
	{ "a", INPUT_GAMEPAD_A }, { "b", INPUT_GAMEPAD_B }, { "x", INPUT_GAMEPAD_X }, { "y", INPUT_GAMEPAD_Y },
	{ "back", INPUT_GAMEPAD_BACK }, { "guide", 0 }, { "start", INPUT_GAMEPAD_START },
	{ "leftstick", INPUT_GAMEPAD_LEFT_THUMB }, { "rightstick", INPUT_GAMEPAD_RIGHT_THUMB },
	{ "leftshoulder", INPUT_GAMEPAD_LEFT_SHOULDER }, { "rightshoulder", INPUT_GAMEPAD_RIGHT_SHOULDER },
	{ "dpup", INPUT_GAMEPAD_DPAD_UP }, { "dpdown", INPUT_GAMEPAD_DPAD_DOWN },
	{ "dpleft", INPUT_GAMEPAD_DPAD_LEFT }, { "dpright", INPUT_GAMEPAD_DPAD_RIGHT } };
static const char* const s_axes[] = { "leftx", "lefty", "rightx", "righty", "lefttrigger", "righttrigger" };
enum { BUTTONS = sizeof(s_buttons) / sizeof(s_buttons[0]), AXES = 6, NONE = -1, PRESSED = 16384 };

int PsyX_LookupKeyboardMapping(const char*, int def) { return def; }

/* PsyCross has a strings.h of its own, which hides the C library's strcasecmp. */
static bool same_name(const char* a, const char* b)
{
	while (*a && (*a | 32) == (*b | 32)) a++, b++;
	return !*a && !*b;
}

/* What config.ini doesn't set (it has no section for the menus): as in PsyCross. */
enum { AXIS = CONTROLLER_MAP_FLAG_AXIS };
static PsyXControllerMapping default_mapping()
{
	PsyXControllerMapping m = {};
	m.gc_cross = 0; m.gc_circle = 1; m.gc_square = 2; m.gc_triangle = 3;
	m.gc_select = 4; m.gc_start = 6; m.gc_l3 = 7; m.gc_r3 = 8; m.gc_l1 = 9; m.gc_r1 = 10;
	m.gc_dpad_up = 11; m.gc_dpad_down = 12; m.gc_dpad_left = 13; m.gc_dpad_right = 14;
	m.gc_axis_left_x = 0 | AXIS; m.gc_axis_left_y = 1 | AXIS; m.gc_axis_right_x = 2 | AXIS; m.gc_axis_right_y = 3 | AXIS;
	m.gc_l2 = 4 | AXIS; m.gc_r2 = 5 | AXIS;
	return m;
}
PsyXControllerMapping g_cfg_controllerMapping = default_mapping();

int PsyX_LookupGameControllerMapping(const char* str, int def)
{
	if (!str) return def;
	if (same_name(str, "NONE")) return NONE;
	int flags = CONTROLLER_MAP_FLAG_AXIS;
	for (int i = 0; i < BUTTONS; i++) if (same_name(s_buttons[i].name, str)) return i;
	if (*str == '-') { flags |= CONTROLLER_MAP_FLAG_INVERSE; str++; }
	for (int i = 0; i < AXES; i++) if (same_name(s_axes[i], str)) return i | flags;
	return def;
}

static u_char* s_pads[2];
static bool s_connected[2], s_told[2];
static volatile int s_users[2] = { -1, -1 };	/* the console's number for each player's controller */

static int control(const INPUT_GAMEPAD& p, int map)
{
	if (map == NONE) return 0;
	if (!(map & CONTROLLER_MAP_FLAG_AXIS)) return map >= 0 && map < BUTTONS && (p.buttons & s_buttons[map].mask) ? 32767 : 0;
	int value = 0;
	switch (map & 0xFF)
	{
	case 0: value = p.thumb_lx; break;
	case 1: value = -p.thumb_ly; break;		/* up is negative for SDL and the PSX */
	case 2: value = p.thumb_rx; break;
	case 3: value = -p.thumb_ry; break;
	case 4: value = p.left_trigger * 128; break;
	case 5: value = p.right_trigger * 128; break;
	}
	return map & CONTROLLER_MAP_FLAG_INVERSE ? -value : value;
}

static u_char stick(int value)
{
	if (abs(value) < 7849) return 128;		/* XInput's dead zone for the left stick */
	value = value / 256 + 128;
	return value < 0 ? 0 : value > 255 ? 255 : value;
}

void PsyX_UpdateInput(void)
{
	/* The first two controllers connected, whichever quarter of the ring is lit. */
	unsigned user = 0;
	for (int i = 0; i < 2; i++)
	{
		INPUT_STATE state = {};
		s_connected[i] = false;
		while (!s_connected[i] && user < 4) s_connected[i] = XamInputGetState(user++, 0, &state) == ERROR_SUCCESS;
		if (!s_connected[i]) memset(&state, 0, sizeof(state));
		s_users[i] = s_connected[i] ? (int)user - 1 : -1;
		if (s_connected[i] != s_told[i])
			PsyX_Log_Info("[pad] player %d: %s %u\n", i + 1, s_connected[i] ? "controller" : "none, asked up to", user - 1);
		s_told[i] = s_connected[i];
		if (!s_pads[i]) continue;
		PADRAW* pad = (PADRAW*)s_pads[i];
		pad->status = i && !s_connected[i] ? 0xFF : 0;
		pad->id = i && !s_connected[i] ? 0 : 0x73;
		const PsyXControllerMapping& m = g_cfg_controllerMapping;
		const int order[16] = { m.gc_select, m.gc_l3, m.gc_r3, m.gc_start, m.gc_dpad_up, m.gc_dpad_right, m.gc_dpad_down, m.gc_dpad_left,
			m.gc_l2, m.gc_r2, m.gc_l1, m.gc_r1, m.gc_triangle, m.gc_circle, m.gc_cross, m.gc_square };
		unsigned held = 0;
		for (int b = 0; b < 16; b++) if (control(state.gamepad, order[b]) > PRESSED) held |= 1 << b;
		pad->buttons[0] = ~held; pad->buttons[1] = ~held >> 8;
		pad->analog[0] = stick(control(state.gamepad, m.gc_axis_right_x));
		pad->analog[1] = stick(control(state.gamepad, m.gc_axis_right_y));
		pad->analog[2] = stick(control(state.gamepad, m.gc_axis_left_x));
		pad->analog[3] = stick(control(state.gamepad, m.gc_axis_left_y));
	}
}

}

void PsyX_Pad_InitPad(int port, u_char* data) { if ((unsigned)port < 2) s_pads[port] = data; }

/* The game sets the motors as long as they turn, never to stop: as in PsyCross
 * they stop by themselves, 200 ms after the last time. The vblank thread does
 * it, as the game may be loading. High half: the big motor, table[1], 0 to 255;
 * low half: the small one, on or off for the PSX. */
static volatile unsigned s_motors[2];
static volatile int s_motorsUntil[2];	/* vblanks */

void PsyX_Pad_Vibrate(int, int slot, unsigned char* table, int len)
{
	if ((unsigned)slot > 1 || len <= 0) return;
	const unsigned big = len > 1 ? table[1] * 257 : 0;
	s_motors[slot] = (big && big < 4096 ? 4096 : big) << 16 | (table[0] ? 0x8000 : 0);
	s_motorsUntil[slot] = s_vblanks + 10;
}

static void update_motors()
{
	static unsigned set[2];
	static int user[2] = { -1, -1 };
	for (int i = 0; i < 2; i++)
	{
		const int now = s_users[i];
		const unsigned wanted = s_vblanks - s_motorsUntil[i] < 0 ? s_motors[i] : 0;
		if (now == user[i] && wanted == set[i]) continue;
		const INPUT_VIBRATION still = { 0, 0 }, speed = { (uint16_t)(wanted >> 16), (uint16_t)wanted };
		if (user[i] >= 0 && user[i] != now) XamInputSetState(user[i], 0, &still);
		if (now >= 0)
		{
			const uint32_t result = XamInputSetState(now, 0, &speed);
			static uint32_t last = ~0u;
			static int told;
			if (wanted && (told < 5 || result != last))
			{
				told++; last = result;
				xsdk_log_write("[pad] controller %d: motors %04X %04X, result %u", now, (unsigned)speed.left_motor_speed,
					(unsigned)speed.right_motor_speed, (unsigned)result);
			}
		}
		user[i] = now; set[i] = wanted;
	}
}

int PsyX_Pad_GetStatus(int mtap, int slot) { return mtap == 0 && (slot == 0 || (slot == 1 && s_connected[1])); }

/* Only a disc image's reader uses these; the console reads files. */
SDL_mutex* SDL_CreateMutex(void) { return 0; }
int SDL_LockMutex(SDL_mutex*) { return 0; }
int SDL_UnlockMutex(SDL_mutex*) { return 0; }
SDL_Thread* SDL_CreateThread(SDL_ThreadFunction, const char*, void*) { return 0; }
void SDL_WaitThread(SDL_Thread*, int*) {}
void SDL_Delay(Uint32 ms) { xsdk_thread_sleep(ms); }

/* xSDK's C library declares glob but lacks it. Enough for utils/fs.cpp, whose
 * one search is for files of one extension in a folder. */
extern "C" int glob(const char* pattern, int, int (*)(const char*, int), glob_t* found)
{
	memset(found, 0, sizeof(*found));
	const char* star = strstr(pattern, "/*");
	if (!star || star - pattern > 200) return GLOB_NOMATCH;
	const char* ending = star + 2;
	char folder[256];
	const int length = star - pattern;
	memcpy(folder, pattern, length); folder[length] = 0;
	DIR* dir = opendir(folder);
	if (!dir) return GLOB_NOMATCH;
	while (dirent* entry = readdir(dir))
	{
		const int name = strlen(entry->d_name), end = strlen(ending);
		if (entry->d_name[0] == '.' || name < end || !same_name(entry->d_name + name - end, ending)) continue;
		char** paths = (char**)realloc(found->gl_pathv, (found->gl_pathc + 2) * sizeof(char*));
		char* path = (char*)malloc(length + name + 2);
		if (paths) found->gl_pathv = paths;
		if (!paths || !path) { free(path); break; }
		sprintf(path, "%s/%s", folder, entry->d_name);
		paths[found->gl_pathc++] = path; paths[found->gl_pathc] = 0;
	}
	closedir(dir);
	return found->gl_pathc ? 0 : GLOB_NOMATCH;
}

extern "C" void globfree(glob_t* found)
{
	for (unsigned i = 0; i < (unsigned)found->gl_pathc; i++) free(found->gl_pathv[i]);
	free(found->gl_pathv);
	memset(found, 0, sizeof(*found));
}
