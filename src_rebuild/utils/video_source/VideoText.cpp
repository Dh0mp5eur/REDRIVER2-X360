// Text over the movies, for every player: subtitles and credits.
#include "VideoText.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver2.h"

#include "C/system.h"
#include "C/E3stuff.h"
#include "C/dr2endian.h"
#include "C/fmv_font.h"

// Partially decompiled function from FMV EXE
void InitFMVFont()
{
	int i;
	RECT16 fontRect;

	DrawSync(0);
	LoadClut((u_long*)(fmvFont + 20),960,72);
	DrawSync(0);

	fontRect.x = 960;
	fontRect.y = 0;
	fontRect.w = 64;
	fontRect.h = 72;

	LoadImage2(&fontRect,(u_long*)(fmvFont + 64));
	DrawSync(0);
}

POLY_FT4 fmvTextPolys[512];

// partially decompiled
void PrintFMVText(char *str, int x, short y, int brightness)
{
	u_char chr;
	char *ptr;
	int x_ofs;
	int i;
	int str_w;
	int drawnChars;
	OTTYPE ot;
	POLY_FT4* poly;

	ClearOTagR((u_long*)&ot, 1);
	poly = fmvTextPolys;

	str_w = 0;

	if (brightness > 128) 
		brightness = 128;

	i = 0;
	while (chr = str[i], chr != 0) 
	{
		if (chr == 32)
			str_w += 4;
		else
			str_w += fmvFontUV[chr].w;
		i++;
	}

	x_ofs = x - str_w / 2;

	drawnChars = 0;

	ptr = (char *)str;
	while( true )
	{
		chr = *ptr;
		ptr++;
	
		if (chr == 0 || drawnChars > 511) 
			break;
		
		if (chr == 32)	// space
		{
			x_ofs += 4;
		}
		else
		{
			// [A] without the last row, empty in every character: below the font's
			// last ones is its palette, which a smoothed picture would show
			const int h = fmvFontUV[chr].h - 1;

			setPolyFT4(poly);
			
			poly->x0 = x_ofs;
			poly->y0 = y;
			poly->x1 = x_ofs + fmvFontUV[chr].w;
			poly->y1 = y;
			poly->x2 = x_ofs;
			poly->y2 = y + h;
			poly->x3 = x_ofs + fmvFontUV[chr].w;
			poly->y3 = y + h;
			poly->u0 = fmvFontUV[chr].u;
			poly->v0 = fmvFontUV[chr].v;
			poly->u1 = fmvFontUV[chr].u + fmvFontUV[chr].w;
			poly->v1 = fmvFontUV[chr].v;
			poly->u2 = fmvFontUV[chr].u;
			poly->v2 = fmvFontUV[chr].v + h;
			poly->u3 = fmvFontUV[chr].u + fmvFontUV[chr].w;
			poly->v3 = fmvFontUV[chr].v + h;
			poly->tpage = getTPage(0,0, 960, 0);
			poly->clut = getClut(960, 72);

			poly->r0 = brightness;
			poly->g0 = brightness;
			poly->b0 = brightness;

			addPrim(&ot, poly);
			
			x_ofs += fmvFontUV[chr].w;
			drawnChars++;
			poly++;
		}
	}

	DrawOTag((u_long*)&ot);
}

struct SUBTITLE
{
	ushort startframe;
	ushort endframe;
	ushort x;
	ushort y;
	ushort unk3;
	ushort unk4;
	char text[32];
};

SUBTITLE g_Subtitles[128];
int g_NumSubtitles = 0;

void InitSubtitles(char* filename)
{
	int size;

	g_NumSubtitles = 0;

	if(!filename || !FileExists(filename))
		return;

	size = Loadfile(filename, (char*)_other_buffer) - (int)sizeof(int);

	if (size < 0)
		return;

	SwapLE32((void*)_other_buffer, 1);
	g_NumSubtitles = *(int*)_other_buffer;

	// [A] three of the game's files count one more than they have
	if (g_NumSubtitles > size / (int)sizeof(SUBTITLE))
		g_NumSubtitles = size / (int)sizeof(SUBTITLE);

	if (g_NumSubtitles > 128)
		g_NumSubtitles = 128;

	memcpy(g_Subtitles, (char*)_other_buffer + sizeof(int), sizeof(SUBTITLE) * g_NumSubtitles);

	for (int i = 0; i < g_NumSubtitles; i++)
	{
		SwapLE16(&g_Subtitles[i], 6);
		g_Subtitles[i].text[31] = 0;
	}
}

char* g_CreditsBuffer = NULL;
char* g_CreditsLines[512];

void InitCredits(const char* filename)
{
	memset(g_CreditsLines, 0, sizeof(g_CreditsLines));
	
	FILE* credFile = fopen(filename, "rb");
	if (credFile)
	{
		fseek(credFile, 0, SEEK_END);
		int credits_buffer_size = ftell(credFile);
		fseek(credFile, 0, SEEK_SET);

		g_CreditsBuffer = (char*)malloc(credits_buffer_size + 1);

		fread(g_CreditsBuffer, 1, credits_buffer_size, credFile);
		g_CreditsBuffer[credits_buffer_size] = 0;

		fclose(credFile);
	}

	if(g_CreditsBuffer)
	{
		// make credits into lines
		char* str = g_CreditsBuffer;
		int numCreditsLines = 0;

		while(*str && numCreditsLines < 512)
		{
			if(!g_CreditsLines[numCreditsLines])
				g_CreditsLines[numCreditsLines] = str;
			
			if(*str == '\r')
			{
				*str = '\0';
				
				if (*++str == '\n')
					numCreditsLines++;
			}
			else if(*str == '\n')
			{
				*str = '\0';
				numCreditsLines++;
			}
			
			str++;
		}
	}
}

void FreeCredits()
{
	if (g_CreditsBuffer)
		free(g_CreditsBuffer);
	g_CreditsBuffer = NULL;
	memset(g_CreditsLines, 0, sizeof(g_CreditsLines));
}

void PrintSubtitleText(SUBTITLE* sub)
{
	char* str = sub->text;

	// skip some trailing spaces
	while (isspace((u_char)*str)) {
		str++;
	}

	PrintFMVText(str, 256, sub->y - 25, 128);
}

void DisplaySubtitles(int frame_number)
{
	// draw subtitie text
	for (int i = 0; i < g_NumSubtitles; i++)
	{
		if(frame_number >= g_Subtitles[i].startframe && frame_number <= g_Subtitles[i].endframe)
			PrintSubtitleText(&g_Subtitles[i]);
	}
}

#define CREDITS_START_FRAME				700
#define CREDITS_STOP_FRAME				5450
#define CREDITS_FADE_START_FRAME		PAL_OR_NTSC(5900, 5600)	// the American movie has 5698 pictures

void DisplayCredits(int frame_number)
{
	int i;

	if (frame_number < CREDITS_START_FRAME)
		return;

	int frame = frame_number;

	if (frame > CREDITS_STOP_FRAME)
		frame = CREDITS_STOP_FRAME;
	
	int height = (frame - CREDITS_START_FRAME) * 30 >> 5;

	int fade = 0;
	if (frame_number > CREDITS_FADE_START_FRAME)
	{
		fade = (frame_number - CREDITS_FADE_START_FRAME) * 2;
		if (fade > 128)
			fade = 128;
	}

	for(i = 0; i < 512; i++)
	{
		int text_h = 250 - height + i * 16;
		
		if (text_h < -20 || text_h > 260)
			continue;
		
		char* str = g_CreditsLines[i];

		if(str)
			PrintFMVText(str, 256, text_h, 128 - fade);
	}
}
