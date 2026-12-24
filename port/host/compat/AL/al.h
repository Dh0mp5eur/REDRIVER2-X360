/* Headless stand-in for the OpenAL symbols xaplay.c references. */
#ifndef HOST_AL_H
#define HOST_AL_H
typedef unsigned int ALuint; typedef int ALint; typedef int ALenum;
typedef int ALsizei; typedef float ALfloat;
#define AL_NONE 0
#define AL_TRUE 1
#define AL_SOURCE_RELATIVE 0x202
#define AL_LOOPING 0x1007
#define AL_BUFFER 0x1009
#define AL_GAIN 0x100A
#define AL_SOURCE_STATE 0x1010
#define AL_STOPPED 0x1014
void alGenSources(ALsizei n, ALuint* sources);
void alDeleteSources(ALsizei n, const ALuint* sources);
void alSourcei(ALuint source, ALenum param, ALint value);
void alSourcef(ALuint source, ALenum param, ALfloat value);
void alGetSourcei(ALuint source, ALenum param, ALint* value);
void alSourcePlay(ALuint source);
void alSourceStop(ALuint source);
void alSourcePause(ALuint source);
#endif
