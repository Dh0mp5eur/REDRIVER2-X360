/* Headless stand-in for the SDL2 symbols REDRIVER2 references. */
#ifndef HOST_SDL_H
#define HOST_SDL_H
#include <stdint.h>
#include <stdlib.h>
#include <stddef.h>
typedef uint8_t Uint8; typedef uint16_t Uint16; typedef int16_t Sint16;
typedef uint32_t Uint32; typedef int32_t Sint32;
typedef struct SDL_Window SDL_Window;
typedef struct SDL_Thread SDL_Thread;
typedef struct SDL_mutex SDL_mutex;
typedef struct SDL_Texture SDL_Texture;
typedef struct SDL_Rect { int x, y, w, h; } SDL_Rect;
typedef struct SDL_Surface { int w, h, pitch; void* pixels; } SDL_Surface;
typedef int (*SDL_ThreadFunction)(void*);
#define SDL_WINDOWPOS_UNDEFINED 0
#define SDL_WINDOW_TOOLTIP 0
#define SDL_MESSAGEBOX_ERROR 0x10
#define SDL_MESSAGEBOX_INFORMATION 0x40
enum { SDL_SCANCODE_A = 4, SDL_SCANCODE_D = 7, SDL_SCANCODE_S = 22, SDL_SCANCODE_W = 26,
	SDL_SCANCODE_1 = 30, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_0 = 39,
	SDL_SCANCODE_BACKSPACE = 42, SDL_SCANCODE_F7 = 64, SDL_SCANCODE_PAGEUP = 75,
	SDL_SCANCODE_PAGEDOWN = 78, SDL_SCANCODE_KP_DIVIDE = 84, SDL_SCANCODE_KP_MULTIPLY,
	SDL_SCANCODE_KP_MINUS, SDL_SCANCODE_KP_PLUS, SDL_SCANCODE_LCTRL = 224,
	SDL_SCANCODE_LSHIFT, SDL_SCANCODE_LALT };
int SDL_ShowSimpleMessageBox(Uint32 flags, const char* title, const char* message, SDL_Window* window);
const char* SDL_GetError(void);
void SDL_Delay(Uint32 ms);
#define SDL_malloc malloc
#define SDL_free free
SDL_mutex* SDL_CreateMutex(void);
int SDL_LockMutex(SDL_mutex*);
int SDL_UnlockMutex(SDL_mutex*);
SDL_Thread* SDL_CreateThread(SDL_ThreadFunction fn, const char* name, void* data);
void SDL_WaitThread(SDL_Thread*, int* status);
SDL_Window* SDL_CreateWindow(const char* title, int x, int y, int w, int h, Uint32 flags);
SDL_Surface* SDL_GetWindowSurface(SDL_Window*);
int SDL_UpdateWindowSurface(SDL_Window*);
SDL_Surface* SDL_CreateRGBSurface(Uint32 flags, int w, int h, int depth, Uint32 r, Uint32 g, Uint32 b, Uint32 a);
void SDL_FreeSurface(SDL_Surface*);
int SDL_LockSurface(SDL_Surface*);
void SDL_UnlockSurface(SDL_Surface*);
int SDL_BlitScaled(SDL_Surface* src, const SDL_Rect* sr, SDL_Surface* dst, SDL_Rect* dr);
#endif
