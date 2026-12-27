/* Headless window, input, timing and logging. Time only moves when the game
 * asks for it, so two builds given the same inputs see the same vblanks. */
#include <stdio.h>
#include <stdarg.h>
#include <execinfo.h>
#include <signal.h>
#include <ucontext.h>
#include <stdlib.h>
#include <unistd.h>
#include "psx/types.h"
#include "psx/libgte.h"
#include "psx/libgpu.h"
#include "psx/libetc.h"
#include "psx/libpad.h"
#include <string.h>
#include "PsyX/PsyX_public.h"
#include "PsyX/PsyX_globals.h"
#include "../pad/PsyX_pad.h"
#include "SDL.h"
#include "../../pad/pad.h"
#include "trace.h"
#include "../../audio/audio.h"
#include "PsyX/PsyX_render.h"
#ifdef HOST_VK
#include "../../render/render.h"
unsigned g_traceVRAM = TRACE_HASH_INIT;
#endif

PsyXKeyboardMapping g_cfg_keyboardMapping;
int g_cfg_controllerToSlotMapping[2] = { 0, -1 };
GameOnTextInputHandler g_cfg_gameOnTextInput;
int g_cfg_swapInterval = 1;
#ifdef HOST_GPU
int g_cfg_pgxpZBuffer = 1, g_cfg_bilinearFiltering = 1, g_cfg_pgxpTextureCorrection = 1;	/* config.ini's */
#elif !defined(HOST_VK)
int g_cfg_pgxpZBuffer, g_cfg_bilinearFiltering, g_cfg_pgxpTextureCorrection;
#endif
GameDebugKeysHandlerFunc g_dbg_gameDebugKeys;
GameDebugMouseHandlerFunc g_dbg_gameDebugMouse;
int g_vmode = -1;

extern void (*vsync_callback)(void);
static int s_vblanks;

static u_char* s_pads[2];

static void tick(int n)
{
	while (n-- > 0)
	{
		s_vblanks++;
		for (int i = 0; i < 2; i++)
		{
			if (!s_pads[i]) continue;
			const unsigned held = trace_pad(s_vblanks + i * 100000), b = ~held;
			PADRAW* pad = (PADRAW*)s_pads[i];
			pad->status = 0; pad->id = 0x73;
			pad->buttons[0] = b >> 8; pad->buttons[1] = b;
			memset(pad->analog, 128, 4);
			if (held >> 16 & 5) pad->analog[3] = held >> 16 & 1 ? 0 : 255;
			if (held >> 16 & 10) pad->analog[2] = held >> 16 & 8 ? 0 : 255;
			PadState state;
			if (trace_pad360(s_vblanks, state)) Pad_Convert(i, state, pad);
		}
		if (vsync_callback) vsync_callback();
		trace_sound(g_vmode);
	}
}

/* Raw return addresses; resolve them with addr2line -Cfie <binary>. */
static void crash_handler(int sig, siginfo_t* info, void* context)
{
	void* frames[32];
	void* data = info->si_addr;
	fprintf(stderr, "[host] signal %d at vblank %d, address %p\n", sig, s_vblanks, data);
#ifdef __powerpc__
	/* backtrace() fails under qemu: follow the stack back chain */
	unsigned long* regs = ((ucontext_t*)context)->uc_mcontext.uc_regs->gregs;
	fprintf(stderr, "[host] stack, backtrace: 0x%lx 0x%lx", regs[32], regs[36]);
	unsigned long* sp = (unsigned long*)regs[1];
	for (int i = 0; i < 24 && sp && *sp > (unsigned long)sp; i++)
	{
		sp = (unsigned long*)*sp;
		fprintf(stderr, " 0x%lx", sp[1]);
	}
	fprintf(stderr, "\n");
	fflush(stderr);
	_exit(128 + sig);
#endif
	int n = backtrace(frames, 32);
	fprintf(stderr, "[host] stack, backtrace:");
	for (int i = 0; i < n; i++) fprintf(stderr, " %p", frames[i]);
	fprintf(stderr, "\n");
	_exit(128 + sig);
}

static void log_line(const char* level, const char* fmt, va_list ap)
{
	printf("[%s] ", level);
	vprintf(fmt, ap);
	fflush(stdout);
}
#define LOGGER(name, level) \
	void name(const char* fmt, ...) { va_list ap; va_start(ap, fmt); log_line(level, fmt, ap); va_end(ap); }

extern "C" {
LOGGER(PsyX_Log, "log")
LOGGER(PsyX_Log_Info, "info")
LOGGER(PsyX_Log_Warning, "warn")
LOGGER(PsyX_Log_Error, "error")

void PsyX_Initialise(char* name, int, int, int)
{
	printf("[host] %s, headless\n", name);
	trace_init();
#ifdef HOST_VK
	Render_Init();
#endif
	struct sigaction action = {};
	action.sa_sigaction = crash_handler;
	action.sa_flags = SA_SIGINFO;
	const int signals[] = { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT, SIGTERM }; // SIGTERM: timeout, shows where it was stuck
	for (unsigned i = 0; i < sizeof(signals) / sizeof(signals[0]); i++) sigaction(signals[i], &action, 0);
}
void PsyX_Shutdown(void) {}
#ifdef HOST_VK
void PsyX_GetScreenSize(int* w, int* h) { *w = g_windowWidth; *h = g_windowHeight; }
#else
void PsyX_GetScreenSize(int* w, int* h) { *w = 640; *h = 480; }
#endif
void PsyX_SetCursorPosition(int, int) {}
void PsyX_SetCursorRelative(int) {}
#ifdef HOST_VK
void PsyX_EndScene(void) { if (Render_EndScene()) trace_frame(); tick(1); }
#else
char PsyX_BeginScene(void) { return 1; }
#ifdef HOST_GPU
void PsyX_EndScene(void) { PGXP_ClearCache(); trace_frame(); tick(1); }
#else
void PsyX_EndScene(void) { tick(1); }
#endif
extern int gPalVersion;
void PsyX_GetPSXWidescreenMappedViewport(struct _RECT16* r) { r->x = 0; r->y = 0; r->w = 320; r->h = gPalVersion ? 256 : 240; }
#endif
void PsyX_UpdateInput(void) {}
int PsyX_LookupKeyboardMapping(const char*, int def) { return def; }
void PsyX_WaitForTimestep(int count) { tick(count); }
void PsyX_EnableSwapInterval(int) {}
void PsyX_SetSwapInterval(int) {}
int PsyX_Sys_SetVMode(int mode) { int old = g_vmode; g_vmode = mode; return old; }
/* Advances on every query so that busy-wait loops terminate. */
int PsyX_Sys_GetVBlankCount() { tick(1); return s_vblanks; }
}

/* Connected when HOST_PAD (port 1) or HOST_PAD2 (port 2) is set. */
void PsyX_Pad_InitPad(int port, u_char* data) { if (getenv(port ? "HOST_PAD2" : "HOST_PAD")) s_pads[port] = data; }
void PsyX_Pad_Vibrate(int, int slot, unsigned char* table, int len) { trace_motors(slot, table, len); }
int PsyX_Pad_GetStatus(int port, int slot) { return port == 0 && (unsigned)slot < 2 && s_pads[slot]; }

int SDL_ShowSimpleMessageBox(Uint32, const char* title, const char* message, SDL_Window*)
{
	printf("[messagebox] %s: %s\n", title, message);
	fflush(stdout);
	return 0;
}
const char* SDL_GetError(void) { return "headless"; }
SDL_mutex* SDL_CreateMutex(void) { return 0; }
int SDL_LockMutex(SDL_mutex*) { return 0; }
int SDL_UnlockMutex(SDL_mutex*) { return 0; }
SDL_Thread* SDL_CreateThread(SDL_ThreadFunction, const char*, void*) { return 0; }
void SDL_WaitThread(SDL_Thread*, int*) {}
