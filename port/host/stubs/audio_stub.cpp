/* Silent SPU and OpenAL. LIBSPU and the XM player stay real. Sample uploads and
 * voice commands are hashed into the trace. */
#include <string.h>
#include "psx/libspu.h"
#include "../audio/PsyX_SPUAL.h"
#include "../../utils/audio_source/snd_al_source.h"
#include "trace.h"

unsigned g_traceSound = TRACE_HASH_INIT;
static void sound_int(unsigned v) { g_traceSound = (g_traceSound ^ v) * TRACE_HASH_MUL; }

int PsyX_SPUAL_InitSound() { return 1; }
void PsyX_SPUAL_ShutdownSound() {}
static int s_spu_top = 0x1010;
int PsyX_SPUAL_Alloc(int size) { int a = s_spu_top; s_spu_top += (size + 7) & ~7; return a; }
int PsyX_SPUAL_InitAlloc(int num, char*) { s_spu_top = 0x1010; return num; }
void PsyX_SPUAL_Free(u_int) {}
u_int PsyX_SPUAL_Write(u_char* data, u_int size)
{
	sound_int(size);
	for (u_int i = 0; i < size; i++) sound_int(data[i]);
	return size;
}
u_int PsyX_SPUAL_Read(u_char* addr, u_int size) { memset(addr, 0, size); return size; }
u_int PsyX_SPUAL_SetTransferStartAddr(u_int addr) { sound_int(addr); return addr; }
void PsyX_SPUAL_GetVoiceVolume(int, short* l, short* r) { *l = 0; *r = 0; }
void PsyX_SPUAL_GetVoicePitch(int, u_short* pitch) { *pitch = 0; }
void PsyX_SPUAL_SetVoiceAttr(SpuVoiceAttr* a)
{
	u_int m = a->mask;
	sound_int(a->voice); sound_int(m);
	if (!m || (m & SPU_VOICE_VOLL)) sound_int(a->volume.left);
	if (!m || (m & SPU_VOICE_VOLR)) sound_int(a->volume.right);
	if (!m || (m & SPU_VOICE_PITCH)) sound_int(a->pitch);
	if (!m || (m & SPU_VOICE_WDSA)) sound_int(a->addr);
	if (!m || (m & SPU_VOICE_LSAX)) sound_int(a->loop_addr);
}
void PsyX_SPUAL_SetKey(int on, u_int voices) { sound_int(on); sound_int(voices); }
int PsyX_SPUAL_GetKeyStatus(u_int) { return 0; }
void PsyX_SPUAL_GetAllKeysStatus(char* status) { memset(status, 0, 24); }
int PsyX_SPUAL_SetMute(int on) { return on; }
int PsyX_SPUAL_SetReverb(int on) { return on; }
int PsyX_SPUAL_GetReverbState() { return 0; }
u_int PsyX_SPUAL_SetReverbVoice(int, u_int bit) { return bit; }
u_int PsyX_SPUAL_GetReverbVoice() { return 0; }

void alGenSources(ALsizei n, ALuint* s) { while (n-- > 0) s[n] = 1; }
void alDeleteSources(ALsizei, const ALuint*) {}
void alSourcei(ALuint, ALenum, ALint) {}
void alSourcef(ALuint, ALenum, ALfloat) {}
void alGetSourcei(ALuint, ALenum, ALint* v) { *v = AL_STOPPED; }
void alSourcePlay(ALuint) {}
void alSourceStop(ALuint) {}
void alSourcePause(ALuint) {}
CSoundSource_OpenALCache::CSoundSource_OpenALCache(ISoundSource*) : m_alBuffer(0) {}
void CSoundSource_OpenALCache::Unload() {}
