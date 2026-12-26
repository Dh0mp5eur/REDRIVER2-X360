/* PS1 movies (.STR): their pictures and sound, decoded in software. */
#pragma once

enum
{
	STR_SECTOR = 2336,			/* a CD sector less its sync and header: 8 bytes of subheader, then the data */
	STR_PAYLOAD = 2016,			/* a video sector's share of a picture */
	STR_MAX_SECTORS = 10,		/* a picture's */
	STR_MAX_W = 320, STR_MAX_H = 256,
	XA_FRAMES = 2016			/* a stereo sector's */
};

/* What one sector holds. */
struct StrSector
{
	enum { NOTHING, VIDEO, AUDIO } kind;
	int chunk, chunks, frame, bytes, width, height;	/* VIDEO: its place in its picture, from 0; the picture's number, from 1 */
	int rate;										/* AUDIO */
	const unsigned char* data;
};
StrSector Str_Parse(const unsigned char* sector);

/* Pictures a second, from those among a movie's first sectors: 25 on the European discs, 30
 * on the American ones. The drive gives 150 sectors a second. */
static inline int Str_Rate(int pictures, int sectors) { return pictures * 150 * 2 > sectors * 55 ? 30 : 25; }

/* A picture's bitstream, versions 2 and 3, to rows of R, G, B, 255 bytes; false if it's damaged. */
bool Str_Decode(const unsigned char* data, int bytes, int width, int height, unsigned char* rgba);

/* An AUDIO sector (4-bit stereo) to XA_FRAMES frames. history: 4 numbers, 0 at the movie's start. */
void Xa_Decode(const unsigned char* data, short* out, int* history);
