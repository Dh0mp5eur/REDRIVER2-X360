/* Frame trace, identical on both hosts if the port is right (see trace.cpp). */
#pragma once
#define TRACE_HASH_INIT 2166136261u
#define TRACE_HASH_MUL 16777619u

extern unsigned g_traceHash, g_traceVRAM, g_traceSound;
extern int g_tracePrims, g_traceDumping;
static inline void trace_byte(unsigned v) { g_traceHash = (g_traceHash ^ (v & 255)) * TRACE_HASH_MUL; }
void trace_print(const char* fmt, ...);
#define trace_dump(...) do { if (g_traceDumping) trace_print(__VA_ARGS__); } while (0)
void trace_init();
void trace_frame();
/* Active-high PSX buttons for this vblank, 0 without HOST_PAD. */
unsigned trace_pad(int vblank);
/* The Xbox 360 controller of HOST_PAD360 for this vblank; false without it. */
struct PadState;
bool trace_pad360(int vblank, PadState& state);
/* Plays one vblank of sound. */
void trace_sound(int vmode);
void trace_motors(int slot, const unsigned char* motors, int count);
