/* Usage: str-test MOVIE.STR [N PICTURE.ppm]. Decodes a whole movie and prints
 * hashes, the same on every machine if the decoder is right; saves picture N. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "video/str.h"

static unsigned hash(unsigned h, const void* data, int bytes)
{
	const unsigned char* p = (const unsigned char*)data;
	while (bytes--) h = (h ^ *p++) * 16777619u;
	return h;
}

int main(int argc, char** argv)
{
	static unsigned char sector[STR_SECTOR], data[STR_MAX_SECTORS * STR_PAYLOAD], rgba[STR_MAX_W * STR_MAX_H * 4];
	static short sound[XA_FRAMES * 2];
	FILE* f = argc > 1 ? fopen(argv[1], "rb") : 0;
	if (!f) return 2;
	int pictures = 0, damaged = 0, odd = 0, sounds = 0, got = 0, at = 0, history[4] = {}, peak = 0, rate = 0;
	unsigned h = 2166136261u, hs = h;
	for (; fread(sector, STR_SECTOR, 1, f) == 1; at++)
	{
		const StrSector s = Str_Parse(sector);
		if (s.kind == StrSector::AUDIO)
		{
			if (at % 16 != 15 || s.rate != 18900) odd++;
			Xa_Decode(s.data, sound, history);
			for (int i = 0; i < XA_FRAMES * 2; i++)
			{
				const unsigned char le[2] = { (unsigned char)sound[i], (unsigned char)(sound[i] >> 8) };
				hs = hash(hs, le, 2);
				if (abs(sound[i]) > peak) peak = abs(sound[i]);
			}
			sounds++;
		}
		if (s.kind != StrSector::VIDEO) continue;
		if (s.chunk != got) odd++;
		memcpy(data + s.chunk * STR_PAYLOAD, s.data, STR_PAYLOAD);
		got = s.chunk + 1;
		if (got < s.chunks) continue;
		got = 0; pictures++;
		if (pictures == 32) rate = Str_Rate(s.frame, at + 1);	/* as the player does, at about that time */
		if (s.frame != pictures) odd++;
		if (!Str_Decode(data, s.bytes, s.width, s.height, rgba)) { damaged++; continue; }
		h = hash(h, rgba, s.width * s.height * 4);
		if (argc > 3 && pictures == atoi(argv[2]))
		{
			FILE* out = fopen(argv[3], "wb");
			fprintf(out, "P6\n%d %d\n255\n", s.width, s.height);
			for (int i = 0; i < s.width * s.height; i++) fwrite(rgba + i * 4, 1, 3, out);
			fclose(out);
		}
	}
	if (at && abs(pictures * 150 - rate * at) > at) odd++;	/* by more than a picture a second */
	const char* name = strrchr(argv[1], '/');
	printf("%s: %d pictures, %d a second, %08x, %d damaged; %d sound sectors %08x, peak %d; %d out of place\n",
		name ? name + 1 : argv[1], pictures, rate, h, damaged, sounds, hs, peak, odd);
	return damaged || odd || !pictures;
}
