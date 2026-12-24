#include "ReadAVI.h"	// WTF, ostream/fstream
#include "VideoText.h"

#include <PsyX/PsyX_render.h>
#include <PsyX/util/timer.h>
#include <strings.h>

#include "driver2.h"

#include "C/pad.h"
#include "C/system.h"
#include "C/E3stuff.h"
#include "C/fmvplay.h"

#include <AL/al.h>
#include <jpeglib.h>
#include "platform.h"

int UnpackJPEG(unsigned char* src_buf, unsigned src_length, unsigned bpp, unsigned char* dst_buf, int& width, int& height)
{
	// it's rough but it works...
	jpeg_decompress_struct cinfo;
	jpeg_error_mgr jerr;

	cinfo.err = jpeg_std_error(&jerr);
	jpeg_create_decompress(&cinfo);

	jpeg_mem_src(&cinfo, src_buf, src_length);
	jpeg_read_header(&cinfo, TRUE);
	jpeg_start_decompress(&cinfo);

	width = cinfo.image_width;
	height = cinfo.image_height;

	for (u_char* curr_scanline = dst_buf; 
		cinfo.output_scanline < cinfo.output_height; 
		curr_scanline += cinfo.output_width * cinfo.num_components)
	{
		jpeg_read_scanlines(&cinfo, &curr_scanline, 1);
	}

	jpeg_finish_decompress(&cinfo);
	jpeg_destroy_decompress(&cinfo);

	return 0;
}

void SetupMovieRectangle(int image_w, int image_h)
{
	int windowWidth, windowHeight;
	PsyX_GetScreenSize(&windowWidth, &windowHeight);

	float psxScreenW = 320.0f;
	float psxScreenH = 200.0f;	// FIXME: NTSC scaling

	const float video_aspect = float(image_w) / float(image_h);
	const float psx_aspect = (psxScreenH / psxScreenW);
	
	const float image_to_screen_w = float(psxScreenW) / float(windowWidth);// * psx_aspect;
	const float image_to_screen_h = float(psxScreenH) / float(windowHeight);// * psx_aspect;

	const float image_scale = float(windowHeight) / psxScreenH * video_aspect;
	
	float clipRectX = 0;
	float clipRectY = 0;
	float clipRectW = image_to_screen_w * image_scale;
	float clipRectH = image_to_screen_h * image_scale;

	clipRectX -= clipRectW * 0.5f;
	clipRectY -= clipRectH * 0.5f;
	
	u_char l = 0;
	u_char t = 0;
	u_char r = 1;
	u_char b = 1;

#if USE_PGXP
	GR_SetViewPort(0, 0, windowWidth, windowHeight);

	GrVertex blit_vertices[] =
	{
		{ clipRectX+ clipRectW,  clipRectY + clipRectH,		0, 0,    0, 0, 0, 0,	r, t, 0, 0, },
		{ clipRectX, clipRectY,    							0, 0,    0, 0, 0, 0,	l, b, 0, 0, },
		{ clipRectX, clipRectY + clipRectH,    				0, 0,    0, 0, 0, 0,	l, t, 0, 0, },
		
		{ clipRectX + clipRectW, clipRectY,    				0, 0,    0, 0, 0, 0,	r, b, 0, 0, },
		{ clipRectX, clipRectY,    							0, 0,    0, 0, 0, 0,	l, b, 0, 0, },
		{ clipRectX + clipRectW,  clipRectY + clipRectH,    0, 0,    0, 0, 0, 0,	r, t, 0, 0, },
	};
#else
	GR_SetViewPort(0, 0, windowWidth, windowHeight);

	clipRectX *= 2;
	clipRectY *= 2;
	clipRectW *= 2;
	clipRectH *= 2;

	GrVertex blit_vertices[] =
	{
		{ clipRectX+ clipRectW,  clipRectY + clipRectH,		0, 0,    r, t,    0, 0,		0, 0, 		0, 0 },
		{ clipRectX, clipRectY,    							0, 0,    l, b,    0, 0,		0, 0, 		0, 0 },
		{ clipRectX, clipRectY + clipRectH,    				0, 0,    l, t,    0, 0,		0, 0, 		0, 0 },

		{ clipRectX + clipRectW, clipRectY,    				0, 0,    r, b,    0, 0,     0, 0, 		0, 0 },
		{ clipRectX, clipRectY,    							0, 0,    l, b,    0, 0,		0, 0, 		0, 0 },
		{ clipRectX + clipRectW,  clipRectY + clipRectH,    0, 0,    r, t,    0, 0,		0, 0, 		0, 0 },
	};
#endif

	GR_UpdateVertexBuffer(blit_vertices, 6);
}

// send audio buffer
void QueueAudioBuffer(ALuint buffer, ALuint source, ReadAVI::frame_entry_t& frame_entry, ReadAVI::stream_format_auds_t& audio_format, int frame_offset, int frame_size)
{
	ALenum alFormat;

	if (audio_format.block_size_of_data == 8)
		alFormat = audio_format.channels == 2 ? AL_FORMAT_STEREO8 : AL_FORMAT_MONO8;
	else if (audio_format.block_size_of_data == 16)
		alFormat = audio_format.channels == 2 ? AL_FORMAT_STEREO16 : AL_FORMAT_MONO16;
	else
		alFormat = AL_FORMAT_MONO16;

	// upload to specific buffer
	alBufferData(buffer, alFormat, frame_entry.buf + frame_offset, frame_size, audio_format.samples_per_second);

	// queue after uploading
	alSourceQueueBuffers(source, 1, &buffer);
}

const char* fmv_shader =
	"varying vec4 v_texcoord;\n"
	"#ifdef VERTEX\n"
	"	attribute vec4 a_position;\n"
	"	attribute vec4 a_texcoord;\n"
	"	void main() {\n"
	"		v_texcoord = a_texcoord;\n"
	"		gl_Position = vec4(a_position.xy, 0.0, 1.0);\n"
	"	}\n"
	"#else\n"
	"	uniform sampler2D s_texture;\n"
	"	void main() {\n"
	"		fragColor = texture2D(s_texture, v_texcoord.xy);\n"
	"	}\n"
	"#endif\n";

TextureID g_FMVTexture = 0;
ShaderID g_FMVShader = 0;
GLuint g_FMVTextureLoc = 0;

#define DECODE_BUFFER_ALLOC (3840 * 2160 * 3)	// RGB in 4K frame

u_char* g_FMVDecodedImageBuffer = NULL;

void FMVPlayerInitGL()
{
	g_FMVDecodedImageBuffer = (u_char*)malloc(DECODE_BUFFER_ALLOC);	
	memset(g_FMVDecodedImageBuffer, 0, DECODE_BUFFER_ALLOC);
	// FIXME: double buffering?
	
#if defined(RENDERER_OGL) || defined(RENDERER_OGLES)
	glGenTextures(1, &g_FMVTexture);

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, g_FMVTexture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	//glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, 4096, 4096, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);

	glBindTexture(GL_TEXTURE_2D, 0);

	if(!g_FMVShader)
	{
		g_FMVShader = GR_Shader_Compile(fmv_shader, false);
		g_FMVTextureLoc = glGetUniformLocation(g_FMVShader, "s_texture");
	}
#endif
}

void FMVPlayerShutdownGL()
{
	RECT16 rect;
	rect.x = 0;
	rect.y = 0;
	rect.w = 512;
	rect.h = 256;

	free(g_FMVDecodedImageBuffer);
	g_FMVDecodedImageBuffer = NULL;
	
	ClearImage(&rect, 0, 0, 0);
	GR_SwapWindow();

	GR_DestroyTexture(g_FMVTexture);
}

extern void GR_Ortho2D(float left, float right, float bottom, float top, float znear, float zfar);

void DrawFrame(ReadAVI::stream_format_t& stream_format, int frame_number, int credits, int image_w, int image_h)
{
	int windowWidth, windowHeight;
	PsyX_GetScreenSize(&windowWidth, &windowHeight);

	PsyX_BeginScene();

	GR_Clear(0, 0, windowWidth, windowHeight, 0, 0, 0);
	
	GR_SetShader(g_FMVShader);
	GR_SetTexture(g_FMVTexture, (TexFormat)-1);

	glUniform1i(g_FMVTextureLoc, 0);
	glBindTexture(GL_TEXTURE_2D, g_FMVTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, image_w, image_h, 0, GL_RGB, GL_UNSIGNED_BYTE, g_FMVDecodedImageBuffer);

	GR_SetScissorState(0);
	GR_EnableDepth(0);
	GR_SetStencilMode(0);
	GR_SetBlendMode(BM_NONE);
	
	SetupMovieRectangle(stream_format.image_width, stream_format.image_height);

	GR_DrawTriangles(0, 2);

	DisplaySubtitles(frame_number);

	if(credits)
		DisplayCredits(frame_number);
	
	PsyX_EndScene();
}

void DoPlayFMV(RENDER_ARG* arg, int subtitles)
{
	int fd = arg->render - (arg->render % 10);
	if (fd > 0)
		fd /= 10;

	char filename[250];
	sprintf(filename, "%sFMV\\%d\\RENDER%d.STR[0].avi", gDataFolder, fd, arg->render);
	FS_FixPathSlashes(filename);

	ReadAVI readAVI(filename);
	
	// also load subtitle file
	if (subtitles)
	{
		sprintf(filename, "FMV\\%d\\RENDER%d.SBN", fd, arg->render);	
		InitSubtitles(filename);
	}
	else
	{
		InitSubtitles(NULL);
	}

	if(arg->credits)
	{
		sprintf(filename, "%sDATA\\CREDITS.ENG", gDataFolder);
		FS_FixPathSlashes(filename);
	
		InitCredits(filename);
	}

	ReadAVI::avi_header_t avi_header = readAVI.GetAviHeader();

	ReadAVI::stream_format_t stream_format = readAVI.GetVideoFormat();
	ReadAVI::stream_format_auds_t audio_format = readAVI.GetAudioFormat();

	if (strcmp(stream_format.compression_type, "MJPG")) 
	{
		printf("Only MJPG supported\n");
		return;
	}

	ReadAVI::frame_entry_t frame_entry;
	frame_entry.type = (ReadAVI::chunk_type_t)(ReadAVI::ctype_video_data | ReadAVI::ctype_audio_data);
	frame_entry.pointer = 0;

	ALuint audioStreamSource;
	ALuint audioStreamBuffers[4];

	alGenSources(1, &audioStreamSource);
	alGenBuffers(4, audioStreamBuffers);
	alSourcei(audioStreamSource, AL_LOOPING, AL_FALSE);

	// sound.c
	extern int master_volume;

	// set volume
	alSourcef(audioStreamSource, AL_GAIN, (float)master_volume / 16384.0f);

	timerCtx_t fmvTimer;

	Util_InitHPCTimer(&fmvTimer);

	double nextFrameDelay = 0.0;

	int frame_size;
	int queue_counter = 0;

	int fade_out = 0;
	int done_frames = 0;

	Util_GetHPCTime(&fmvTimer, 1);
	
	// main loop
	while (true)
	{
		double delta = Util_GetHPCTime(&fmvTimer, 1);

		if (delta > 1.0)
			delta = 0.0;

		nextFrameDelay -= delta;

		if (nextFrameDelay > 0) // wait for frame
		{
			PsyX_EndScene();
			continue;
		}

		frame_entry.type = (ReadAVI::chunk_type_t)(ReadAVI::ctype_video_data | ReadAVI::ctype_audio_data);
		frame_size = readAVI.GetFrameFromIndex(&frame_entry);

		// done, no frames
		if (frame_size < 0)
			break;

		// handle recap
		if(arg->recap && done_frames > arg->recap)
			break;

		// fade out sound and stop playback
		if (fade_out > 0)
		{
			fade_out -= 18;
			if (fade_out < 0)
				break;

			alSourcef(audioStreamSource, AL_GAIN, float(fade_out) / 255.0f * (float)master_volume / 16384.0f);
		}

		if (frame_size > 0)
		{
			if (frame_entry.type == ReadAVI::ctype_compressed_video_frame)
			{
				int real_frame_width;
				int real_frame_height;
				
				// Do video frame
				int ret = UnpackJPEG(frame_entry.buf, frame_size, stream_format.bits_per_pixel, g_FMVDecodedImageBuffer, real_frame_width, real_frame_height);

				if (ret == 0)
				{
					DrawFrame(stream_format, done_frames, arg->credits, real_frame_width, real_frame_height);
				}

				// set next step time
				if (g_swapInterval == 1)
					nextFrameDelay += double(avi_header.TimeBetweenFrames) / 1000000.0;
				else
					nextFrameDelay = 0.0;
				
				done_frames++;
			}
			else if (frame_entry.type == ReadAVI::ctype_audio_data)
			{
				// Update audio buffer
				ALint state;
				alGetSourcei(audioStreamSource, AL_SOURCE_STATE, &state);

				int numProcessed = 0;
				alGetSourcei(audioStreamSource, AL_BUFFERS_PROCESSED, &numProcessed);

				if (state == AL_STOPPED || numProcessed > 0)
				{
					ALuint qbuffer;

					// stop queued
					if (state == AL_STOPPED)
					{
						alGetSourcei(audioStreamSource, AL_BUFFERS_QUEUED, &numProcessed);

						// dequeue all buffers for restarting
						while (numProcessed--)
							alSourceUnqueueBuffers(audioStreamSource, 1, &qbuffer);

						// restart
						queue_counter = 0;
					}
					else if(numProcessed && queue_counter > 3)
					{
						// dequeue one buffer
						alSourceUnqueueBuffers(audioStreamSource, 1, &qbuffer);
						QueueAudioBuffer(qbuffer, audioStreamSource, frame_entry, audio_format, 0, frame_size);
					}
				}

				// for starting only
				if (queue_counter < 4)
					QueueAudioBuffer(audioStreamBuffers[queue_counter++], audioStreamSource, frame_entry, audio_format, 0, frame_size);

				if((queue_counter > 1 || numProcessed == -1) && state != AL_PLAYING)
					alSourcePlay(audioStreamSource);
			}
		}

		ReadControllers();

		// exit
		if (fade_out == 0 && Pads[0].mapnew > 0)
			fade_out = 255;
	}

	alDeleteSources(1, &audioStreamSource);
	alDeleteBuffers(4, audioStreamBuffers);
}

// FMV main function
int FMV_main(RENDER_ARGS* args)
{
	DISPENV disp;
	DRAWENV draw;

	SpuInit();
	FMVPlayerInitGL();

	InitFMVFont();

	SetupDefDrawEnv(&draw, 0, 0, 512, 256);
	SetupDefDispEnv(&disp, 0, 0, 512, 256);

	draw.dfe = 1;

	draw.clip.x = -512;
	draw.clip.w = 1200;
	draw.clip.y = -1;
	draw.clip.h = 512;
	
	disp.isinter = 0;

	PutDrawEnv(&draw);
	PutDispEnv(&disp);

	GR_SetupClipMode(&draw.clip, draw.dfe);

	for (int i = 0; i < args->nRenders; i++)
	{
		DoPlayFMV(&args->Args[i], args->subtitle);
	}

	FMVPlayerShutdownGL();

	FreeCredits();

	return 0;
}

