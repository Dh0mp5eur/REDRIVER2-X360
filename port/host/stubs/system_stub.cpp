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
#include "PsyX/PsyX_public.h"
#include "PsyX/PsyX_globals.h"
#include "../pad/PsyX_pad.h"
#include "SDL.h"

PsyXControllerMapping g_cfg_controllerMapping;
PsyXKeyboardMapping g_cfg_keyboardMapping;
int g_cfg_controllerToSlotMapping[2] = { 0, -1 };
GameOnTextInputHandler g_cfg_gameOnTextInput;
int g_cfg_swapInterval = 1, g_cfg_pgxpZBuffer, g_cfg_bilinearFiltering, g_cfg_pgxpTextureCorrection;
GameDebugKeysHandlerFunc g_dbg_gameDebugKeys;
GameDebugMouseHandlerFunc g_dbg_gameDebugMouse;
int g_vmode = -1;

extern void (*vsync_callback)(void);
static int s_vblanks;

static void tick(int n)
{
	while (n-- > 0) { s_vblanks++; if (vsync_callback) vsync_callback(); }
}

/* Raw return addresses; resolve them with addr2line -Cfie <binary>. */
static void crash_handler(int sig, siginfo_t* info, void* context)
{
	void* frames[32];
	void* data = info->si_addr;
	fprintf(stderr, "[host] signal %d at vblank %d, address %p\n", sig, s_vblanks, data);
#ifdef __powerpc__
	/* unwinding may fail: give the instruction and link register first */
	unsigned long* regs = ((ucontext_t*)context)->uc_mcontext.uc_regs->gregs;
	fprintf(stderr, "[host] registers, backtrace: 0x%lx 0x%lx\n", regs[32], regs[36]);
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
LOGGER(PsyX_Log_Info, "info")
LOGGER(PsyX_Log_Warning, "warn")
LOGGER(PsyX_Log_Error, "error")

void PsyX_Initialise(char* name, int, int, int)
{
	printf("[host] %s, headless\n", name);
	struct sigaction action = {};
	action.sa_sigaction = crash_handler;
	action.sa_flags = SA_SIGINFO;
	const int signals[] = { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT, SIGTERM }; // SIGTERM: timeout, shows where it was stuck
	for (unsigned i = 0; i < sizeof(signals) / sizeof(signals[0]); i++) sigaction(signals[i], &action, 0);
}
void PsyX_Shutdown(void) {}
void PsyX_GetScreenSize(int* w, int* h) { *w = 640; *h = 480; }
void PsyX_SetCursorPosition(int, int) {}
void PsyX_SetCursorRelative(int) {}
char PsyX_BeginScene(void) { return 1; }
void PsyX_EndScene(void) { tick(1); }
void PsyX_UpdateInput(void) {}
int PsyX_LookupKeyboardMapping(const char*, int def) { return def; }
int PsyX_LookupGameControllerMapping(const char*, int def) { return def; }
void PsyX_GetPSXWidescreenMappedViewport(struct _RECT16* r) { r->x = 0; r->y = 0; r->w = 320; r->h = 256; }
void PsyX_WaitForTimestep(int count) { tick(count); }
void PsyX_EnableSwapInterval(int) {}
void PsyX_SetSwapInterval(int) {}
int PsyX_Sys_SetVMode(int mode) { int old = g_vmode; g_vmode = mode; return old; }
/* Advances on every query so that busy-wait loops terminate. */
int PsyX_Sys_GetVBlankCount() { tick(1); return s_vblanks; }
}

/* No controller yet: scripted input comes with the trace comparison. */
void PsyX_Pad_InitPad(int, u_char*) {}
void PsyX_Pad_Vibrate(int, int, unsigned char*, int) {}
int PsyX_Pad_GetStatus(int, int) { return 0; }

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
