/* The PS1's SPU in software: 24 ADPCM voices with their envelopes, and reverb.
 * The method and much of the arithmetic are ctr360's (platform/native_audio.c,
 * GPL-3.0). Integers only: every machine gives the same samples.
 *
 * Unlike PsyCross's OpenAL one, this has the envelopes, reads loops from SPU
 * memory as they come, and says a voice held at pitch 0 is still on, as the
 * console did. */
#include <pthread.h>
#include <string.h>
#include "psx/libspu.h"
#include "PsyX/PsyX_globals.h"
#include "../audio/PsyX_SPUAL.h"
#include "../../utils/audio_source/snd_al_source.h"
#include "../../utils/audio_source/snd_wav_cache.h"
#include "audio.h"
#include "spu_tables.h"

enum { VOICES = 24, BLOCK = 28, MEMORY = 512 * 1024, FIRST_FREE = 0x1010 };
enum { LOOP_END = 1, REPEAT = 2, LOOP_START = 4 };
enum Phase { OFF, ATTACK, DECAY, SUSTAIN, RELEASE };

struct Voice
{
	SpuVoiceAttr attr;
	unsigned address, repeat, counter, flags;	/* counter: samples into the block, 12 bits of fraction */
	short samples[3 + BLOCK];					/* the last 3 of the block before, then the block */
	int old, older;
	int level, phase;
	unsigned envelope;
	bool on, reverb;
};

static u_char s_memory[MEMORY + 16];	/* a block may start 8 bytes from the end */
static unsigned s_write;
static int s_top = FIRST_FREE;
static Voice s_voices[VOICES];
static bool s_muted, s_reverbOn;
static pthread_mutex_t s_mutex = PTHREAD_MUTEX_INITIALIZER;

struct Lock
{
	Lock() { pthread_mutex_lock(&s_mutex); }
	~Lock() { pthread_mutex_unlock(&s_mutex); }
};

static inline int clamp16(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }

/* ------------------------------------------------------------------ voices */

static void decode_block(Voice& v)
{
	static const int K0[5] = { 0, 60, 115, 98, 122 }, K1[5] = { 0, 0, -52, -55, -60 };
	const u_char* block = s_memory + (v.address & (MEMORY - 8));
	const int shift = block[0] & 15, filter = block[0] >> 4 > 4 ? 4 : block[0] >> 4;
	v.flags = block[1];
	if (v.flags & LOOP_START) v.repeat = v.address;
	for (int i = 0; i < BLOCK; i++)
	{
		const int nibble = block[2 + i / 2] >> (i & 1) * 4 & 15;
		const int sample = clamp16((((nibble ^ 8) - 8) * 4096 >> shift) + (v.old * K0[filter] >> 6) + (v.older * K1[filter] >> 6));
		v.older = v.old; v.old = sample;
		v.samples[3 + i] = sample;
	}
}

static void key_on(Voice& v)
{
	v.address = v.attr.addr;
	v.counter = 0; v.old = v.older = 0;
	memset(v.samples, 0, 3 * sizeof(short));
	decode_block(v);
	v.level = 0; v.envelope = 0; v.phase = ATTACK;
	v.on = true;
}

static void next_block(Voice& v)
{
	memcpy(v.samples, v.samples + BLOCK, 3 * sizeof(short));
	if (v.flags & LOOP_END)
	{
		v.address = v.repeat;
		if (!(v.flags & REPEAT)) { v.phase = OFF; v.level = 0; return; }
	}
	else v.address += 16;
	decode_block(v);
}

static void set_phase(Voice& v, int phase) { v.phase = phase; v.envelope = 0; }

/* One step of the envelope, rate being 5 bits of shift and 2 of step. */
static void envelope_step(Voice& v, int rate, int allOnes, bool exponential, bool decreasing)
{
	if (rate == allOnes) return;
	const int shift = rate >> 2;
	int step = 7 - (rate & 3);
	if (decreasing) step = ~step;
	if (shift < 11) step *= 1 << (11 - shift);
	unsigned count = shift > 11 ? 0x8000u >> (shift - 11) : 0x8000u;
	if (exponential && !decreasing && v.level > 0x6000)
	{
		if (shift < 10) step >>= 2;
		else if (shift >= 11) count >>= 2;
		else { step >>= 1; count >>= 1; }
	}
	else if (exponential && decreasing)
	{
		step = step * v.level / 0x8000;
		if (!step) step = -1;
	}
	v.envelope += count ? count : 1;
	if (!(v.envelope & 0x8000)) return;
	v.envelope &= 0x7FFF;
	v.level += step;
	v.level = v.level > 0x7FFF ? 0x7FFF : v.level < 0 ? 0 : v.level;
}

static void envelope(Voice& v)
{
	const SpuVoiceAttr& a = v.attr;
	switch (v.phase)
	{
	case ATTACK:
		envelope_step(v, a.ar & 127, 127, a.a_mode == SPU_VOICE_EXPIncN, false);
		if (v.level >= 0x7FFF) set_phase(v, DECAY);
		break;
	case DECAY:
	{
		int target = ((a.sl & 15) + 1) * 0x800;
		if (target > 0x7FFF) target = 0x7FFF;
		if (v.level > target) envelope_step(v, (a.dr & 15) << 2, -1, true, true);
		if (v.level <= target) { v.level = target; set_phase(v, SUSTAIN); }
		break;
	}
	case SUSTAIN:
		envelope_step(v, a.sr & 127, 127, a.s_mode == SPU_VOICE_EXPIncN || a.s_mode == SPU_VOICE_EXPDec,
			a.s_mode == SPU_VOICE_LINEARDecN || a.s_mode == SPU_VOICE_EXPDec);
		break;
	case RELEASE:
		envelope_step(v, (a.rr & 31) << 2, 124, a.r_mode == SPU_VOICE_EXPDec, true);
		if (v.level <= 0) v.phase = OFF;
		break;
	}
}

static inline int interpolate(const Voice& v)
{
	const short* s = v.samples + (v.counter >> 12);	/* 3 samples back: the newest is s[3] */
	const int g = v.counter >> 4 & 255;
	return clamp16((s_gauss[255 - g] * s[0] >> 15) + (s_gauss[511 - g] * s[1] >> 15) +
		(s_gauss[256 + g] * s[2] >> 15) + (s_gauss[g] * s[3] >> 15));
}

/* ------------------------------------------------------------------ reverb */

/* Mode 3 (Studio B), the only one the game asks for (AllocateReverb), at its
 * depth, half. Offsets in samples. */
enum { REVERB_SIZE = 0x4840 / 2, REVERB_DEPTH = 0x4000, TAPS = 39 };
enum { V_IIR = 0x70F0, V_COMB1 = 0x4FA8, V_COMB2 = 0xBCE0 - 0x10000, V_COMB3 = 0x4510, V_COMB4 = 0xBEF0 - 0x10000,
	V_WALL = 0xB4C0 - 0x10000, V_APF1 = 0x5280, V_APF2 = 0x4EC0, D_APF1 = 0xB1 * 4, D_APF2 = 0x7F * 4 };
/* left, right */
static const int SAME_TO[2] = { 0x904 * 4, 0x76B * 4 }, SAME_FROM[2] = { 0x76C * 4, 0x5ED * 4 };
static const int CROSS_TO[2] = { 0x5EC * 4, 0x42E * 4 }, CROSS_FROM[2] = { 0x265 * 4, 0x42F * 4 };
static const int COMB1[2] = { 0x824 * 4, 0x65F * 4 }, COMB2[2] = { 0x7A2 * 4, 0x616 * 4 };
static const int COMB3[2] = { 0x50F * 4, 0x305 * 4 }, COMB4[2] = { 0x462 * 4, 0x2B7 * 4 };
static const int APF1[2] = { 0x264 * 4, 0x1B2 * 4 }, APF2[2] = { 0x100 * 4, 0x80 * 4 };

/* The last 39 samples, written twice so that they can be read in a row. */
struct History { short s[TAPS * 2]; };
static struct
{
	short work[REVERB_SIZE];
	History in[2], out[2];
	int cursor, at;
	bool odd;
} s_rev;

static inline short& rev(int offset)
{
	int i = s_rev.cursor + offset;
	if (i >= REVERB_SIZE) i -= REVERB_SIZE;
	return s_rev.work[i < 0 ? i + REVERB_SIZE : i];
}
static inline int mul(int a, int volume) { return (int)((long long)a * volume / 0x8000); }

static inline void push(History& h, int v) { h.s[s_rev.at] = h.s[s_rev.at + TAPS] = clamp16(v); }
static int filter(const History& h)
{
	const short* s = h.s + s_rev.at + 1;	/* the oldest */
	int sum = s[TAPS / 2] * 0x4000;
	long long total = sum;
	for (int i = 0; i < 20; i++) total += s_reverbFir[i] * s[i * 2];
	return clamp16((int)(total / 0x8000));
}

static void reflect(int in, int from, int to)
{
	const int last = rev(to - 1);
	rev(to) = clamp16(mul(in + mul(rev(from), V_WALL) - last, V_IIR) + last);
}

static int all_pass(int in, int at, int delay, int volume)
{
	const int delayed = rev(at - delay), stored = in - mul(delayed, volume);
	rev(at) = clamp16(stored);
	return mul(stored, volume) + delayed;
}

static void reverb(const int* send, int* mix)
{
	int out[2] = { 0, 0 };
	s_rev.odd = !s_rev.odd;
	for (int c = 0; c < 2; c++) push(s_rev.in[c], send[c]);
	if (!s_rev.odd)
	{
		/* in's volume is -1 */
		const int in[2] = { -filter(s_rev.in[0]), -filter(s_rev.in[1]) };
		for (int c = 0; c < 2; c++) reflect(in[c], SAME_FROM[c], SAME_TO[c]);
		for (int c = 0; c < 2; c++) reflect(in[c], CROSS_FROM[c], CROSS_TO[c]);
		for (int c = 0; c < 2; c++)
		{
			int v = mul(rev(COMB1[c]), V_COMB1) + mul(rev(COMB2[c]), V_COMB2) + mul(rev(COMB3[c]), V_COMB3) + mul(rev(COMB4[c]), V_COMB4);
			v = all_pass(v, APF1[c], D_APF1, V_APF1);
			out[c] = all_pass(v, APF2[c], D_APF2, V_APF2);
		}
		if (++s_rev.cursor == REVERB_SIZE) s_rev.cursor = 0;
	}
	for (int c = 0; c < 2; c++)
	{
		push(s_rev.out[c], out[c]);
		mix[c] += mul(clamp16(filter(s_rev.out[c]) * 2), REVERB_DEPTH);
	}
	if (++s_rev.at == TAPS) s_rev.at = 0;
}

/* ------------------------------------------------------------ voices' file */

/* xaplay.c's one OpenAL source, and its buffer: the wave file's own memory. */
enum { INITIAL = 0x1011, PLAYING = 0x1012, PAUSED = 0x1013 };
static struct { const short* data; int frames, channels, rate, at, phase, gain, state; } s_xa;

/* Between b and c, t of 2048. */
static inline int cubic(int a, int b, int c, int d, int t)
{
	const int x3 = 3 * (b - c) + d - a, x2 = 2 * a - 5 * b + 4 * c - d;
	return clamp16(b + ((((x3 * t >> 11) + x2) * t >> 11) + c - a) * t / 4096);
}

static void mix_xa(int* mix)
{
	int s[4][2];
	for (int i = 0; i < 4; i++)
	{
		const int at = s_xa.at + i - 1;
		for (int c = 0; c < 2; c++)
			s[i][c] = at < 0 || at >= s_xa.frames ? 0 : s_xa.data[at * s_xa.channels + (c && s_xa.channels == 2)];
	}
	const int t = (int)((long long)s_xa.phase * 2048 / SPU_RATE);
	for (int c = 0; c < 2; c++) mix[c] += cubic(s[0][c], s[1][c], s[2][c], s[3][c], t) * s_xa.gain >> 12;
	for (s_xa.phase += s_xa.rate; s_xa.phase >= SPU_RATE; s_xa.phase -= SPU_RATE) s_xa.at++;
	if (s_xa.at >= s_xa.frames) s_xa.state = AL_STOPPED;
}

void alGenSources(ALsizei, ALuint* s) { Lock l; memset(&s_xa, 0, sizeof(s_xa)); s_xa.state = INITIAL; s_xa.gain = 4096; *s = 1; }
void alDeleteSources(ALsizei, const ALuint*) { Lock l; memset(&s_xa, 0, sizeof(s_xa)); s_xa.state = AL_STOPPED; }
void alSourcei(ALuint, ALenum, ALint) {}	/* the one buffer */
void alSourcef(ALuint, ALenum what, ALfloat v) { Lock l; if (what == AL_GAIN) s_xa.gain = v < 0 ? 0 : v > 1 ? 4096 : (int)(v * 4096); }
void alGetSourcei(ALuint, ALenum, ALint* v) { Lock l; *v = s_xa.state; }
void alSourcePlay(ALuint)
{
	Lock l;
	if (s_xa.state != PAUSED) s_xa.at = s_xa.phase = 0;
	s_xa.state = s_xa.data ? PLAYING : AL_STOPPED;
}
void alSourceStop(ALuint) { Lock l; if (s_xa.state != INITIAL) s_xa.state = AL_STOPPED; }
void alSourcePause(ALuint) { Lock l; if (s_xa.state == PLAYING) s_xa.state = PAUSED; }

CSoundSource_OpenALCache::CSoundSource_OpenALCache(ISoundSource* source) : m_alBuffer(1)
{
	int size;
	m_format = *source->GetFormat();
	const u_char* data = source->GetDataPtr(size);
	PsyX_Log_Info("[sound] voices: %d bytes, %d Hz, %d channels\n", size, m_format.frequency, m_format.channels);
	Lock l;
	const bool ok = m_format.bitwidth == 16 && (m_format.channels == 1 || m_format.channels == 2);
	s_xa.data = ok ? (const short*)data : 0;
	s_xa.channels = m_format.channels; s_xa.rate = m_format.frequency;
	s_xa.frames = ok ? size / 2 / m_format.channels : 0;
}
void CSoundSource_OpenALCache::Unload() {}

/* ------------------------------------------------------------------ movies */

enum { MOVIE_RING = 65536 };	/* 3.4 s */
static struct { short ring[MOVIE_RING][2]; unsigned written, at; int phase, gain; bool open, playing, ended; } s_movie;

static void mix_movie(int* mix)
{
	if (!s_movie.ended && (int)(s_movie.written - s_movie.at) < 3) return;
	static const short none[2] = { 0, 0 };
	const short* s[4];
	for (int i = 0; i < 4; i++)
	{
		const unsigned at = s_movie.at + i - 1;
		s[i] = (int)at < 0 || at >= s_movie.written ? none : s_movie.ring[at % MOVIE_RING];
	}
	const int t = (int)((long long)s_movie.phase * 2048 / SPU_RATE);
	for (int c = 0; c < 2; c++) mix[c] += cubic(s[0][c], s[1][c], s[2][c], s[3][c], t) * s_movie.gain >> 12;
	for (s_movie.phase += MOVIE_RATE; s_movie.phase >= SPU_RATE; s_movie.phase -= SPU_RATE) s_movie.at++;
}

void Spu_MovieOpen(int gain)
{
	Lock l;
	s_movie.written = s_movie.at = s_movie.phase = 0;
	s_movie.gain = gain; s_movie.open = true; s_movie.playing = s_movie.ended = false;
}
void Spu_MovieWrite(const short* in, int frames)
{
	Lock l;
	for (int i = 0; i < frames; i++, s_movie.written++)
		for (int c = 0; c < 2; c++) s_movie.ring[s_movie.written % MOVIE_RING][c] = in ? in[i * 2 + c] : 0;
}
void Spu_MoviePlay() { Lock l; s_movie.playing = s_movie.open; }
void Spu_MovieEnd() { Lock l; s_movie.ended = true; }
void Spu_MovieGain(int gain) { Lock l; s_movie.gain = gain; }
unsigned Spu_MoviePlayed() { Lock l; return s_movie.at; }
void Spu_MovieClose() { Lock l; s_movie.open = s_movie.playing = false; }

/* ------------------------------------------------------------------ output */

void Spu_Render(short* out, int frames)
{
	Lock l;
	for (; frames > 0; frames--, out += 2)
	{
		int mix[2] = { 0, 0 }, send[2] = { 0, 0 };
		for (int i = 0; i < VOICES; i++)
		{
			Voice& v = s_voices[i];
			if (v.phase == OFF) continue;
			if (v.attr.pitch)
			{
				const int sample = interpolate(v) * v.level >> 15;
				const int left = sample * v.attr.volume.left >> 14, right = sample * v.attr.volume.right >> 14;
				mix[0] += left; mix[1] += right;
				if (v.reverb) { send[0] += left; send[1] += right; }
			}
			envelope(v);
			v.counter += v.attr.pitch > 0x4000 ? 0x4000 : v.attr.pitch;
			if (v.phase != OFF && v.counter >= BLOCK << 12) { v.counter -= BLOCK << 12; next_block(v); }
		}
		if (s_reverbOn) reverb(send, mix);
		if (s_muted) mix[0] = mix[1] = 0;
		if (s_xa.state == PLAYING) mix_xa(mix);
		if (s_movie.playing) mix_movie(mix);
		out[0] = clamp16(mix[0]); out[1] = clamp16(mix[1]);
	}
}

void Spu_Render48(float* left, float* right, int frames)
{
	enum { CHUNK = 128 };
	static short source[4 + CHUNK][2];
	static int at = CHUNK, phase;	/* the output is between source[at + 1] and source[at + 2] */
	for (int i = 0; i < frames; i++)
	{
		if (at >= CHUNK)
		{
			memcpy(source, source + CHUNK, 4 * sizeof(source[0]));
			Spu_Render(source[4], CHUNK);
			at -= CHUNK;
		}
		const int t = phase * 2048 / OUTPUT_RATE;
		const short (*s)[2] = source + at;
		left[i] = cubic(s[0][0], s[1][0], s[2][0], s[3][0], t) / 32768.0f;
		right[i] = cubic(s[0][1], s[1][1], s[2][1], s[3][1], t) / 32768.0f;
		phase += SPU_RATE;
		if (phase >= OUTPUT_RATE) { phase -= OUTPUT_RATE; at++; }
	}
}

/* ---------------------------------------------------------- PsyCross's API */

int PsyX_SPUAL_InitSound() { return 1; }
void PsyX_SPUAL_ShutdownSound() {}
int PsyX_SPUAL_Alloc(int size)
{
	const int at = s_top;
	if (at + size > MEMORY) return -1;
	s_top += (size + 15) & ~15;
	return at;
}
int PsyX_SPUAL_InitAlloc(int num, char*) { s_top = FIRST_FREE; return num; }
void PsyX_SPUAL_Free(u_int) {}
u_int PsyX_SPUAL_SetTransferStartAddr(u_int at) { s_write = at; return at < MEMORY ? at : 0; }

static u_int transfer_size(u_int size)
{
	if (s_write < MEMORY && size <= MEMORY - s_write) return size;
	PsyX_Log_Warning("SPU: transfer of %u bytes at %u goes past its memory\n", size, s_write);
	return s_write < MEMORY ? MEMORY - s_write : 0;
}
u_int PsyX_SPUAL_Write(u_char* data, u_int size) { Lock l; memcpy(s_memory + s_write, data, transfer_size(size)); return size; }
u_int PsyX_SPUAL_Read(u_char* data, u_int size) { Lock l; memcpy(data, s_memory + s_write, transfer_size(size)); return size; }

static short direct_volume(int v) { return v > 0x3FFF ? 0x3FFF : v < -0x4000 ? -0x4000 : v; }

void PsyX_SPUAL_SetVoiceAttr(SpuVoiceAttr* a)
{
	const u_int m = a->mask ? a->mask : ~0u;
	Lock l;
	for (int i = 0; i < VOICES; i++)
	{
		if (!(a->voice & SPU_VOICECH(i))) continue;
		SpuVoiceAttr& to = s_voices[i].attr;
		if (m & SPU_VOICE_VOLL) to.volume.left = direct_volume(a->volume.left);
		if (m & SPU_VOICE_VOLR) to.volume.right = direct_volume(a->volume.right);
		if (m & SPU_VOICE_PITCH) to.pitch = a->pitch;
		if (m & SPU_VOICE_WDSA) to.addr = a->addr;		/* for the next key on */
		if (m & SPU_VOICE_LSAX) s_voices[i].repeat = a->loop_addr;
		if (m & SPU_VOICE_ADSR_AMODE) to.a_mode = a->a_mode;
		if (m & SPU_VOICE_ADSR_SMODE) to.s_mode = a->s_mode;
		if (m & SPU_VOICE_ADSR_RMODE) to.r_mode = a->r_mode;
		if (m & SPU_VOICE_ADSR_AR) to.ar = a->ar;
		if (m & SPU_VOICE_ADSR_DR) to.dr = a->dr;
		if (m & SPU_VOICE_ADSR_SR) to.sr = a->sr;
		if (m & SPU_VOICE_ADSR_RR) to.rr = a->rr;
		if (m & SPU_VOICE_ADSR_SL) to.sl = a->sl;
	}
}
void PsyX_SPUAL_GetVoiceVolume(int i, short* l, short* r)
{
	if (l) *l = s_voices[i].attr.volume.left;
	if (r) *r = s_voices[i].attr.volume.right;
}
void PsyX_SPUAL_GetVoicePitch(int i, u_short* pitch) { *pitch = s_voices[i].attr.pitch; }

void PsyX_SPUAL_SetKey(int on, u_int voices)
{
	Lock l;
	for (int i = 0; i < VOICES; i++)
	{
		if (!(voices & SPU_VOICECH(i))) continue;
		Voice& v = s_voices[i];
		if (on) { key_on(v); continue; }
		v.on = false;
		if (v.phase != OFF) set_phase(v, RELEASE);
	}
}

/* Off as soon as it's asked: the game's waits don't need the release. */
static int key_status(const Voice& v) { return v.on && v.phase != OFF ? SPU_ON : SPU_OFF; }
int PsyX_SPUAL_GetKeyStatus(u_int voice)
{
	Lock l;
	for (int i = 0; i < VOICES; i++) if (voice & SPU_VOICECH(i)) return key_status(s_voices[i]);
	return SPU_OFF;
}
void PsyX_SPUAL_GetAllKeysStatus(char* status) { Lock l; for (int i = 0; i < VOICES; i++) status[i] = key_status(s_voices[i]); }

int PsyX_SPUAL_SetMute(int on) { Lock l; const int was = s_muted; s_muted = on != 0; return was; }
int PsyX_SPUAL_SetReverb(int on) { Lock l; const int was = s_reverbOn; s_reverbOn = on != 0; return was; }
int PsyX_SPUAL_GetReverbState() { return s_reverbOn; }
u_int PsyX_SPUAL_SetReverbVoice(int on, u_int voices)
{
	Lock l;
	for (int i = 0; i < VOICES; i++) if (voices & SPU_VOICECH(i)) s_voices[i].reverb = on > 0;
	return voices;
}
u_int PsyX_SPUAL_GetReverbVoice()
{
	u_int bits = 0;
	for (int i = 0; i < VOICES; i++) if (s_voices[i].reverb) bits |= SPU_VOICECH(i);
	return bits;
}
