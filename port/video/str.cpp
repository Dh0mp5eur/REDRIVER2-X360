/* PS1 movies: the MDEC's work and XA sound, in integers, the same on every machine.
 *
 * The tables, the block layout and the colours are ctr360's (platform/native_str.c,
 * GPL-3.0), from psx-spx's description. Added here: version 3's DC values, which
 * most of Driver 2's movies use, and speed: codes come from tables instead of bit
 * by bit, and the IDCT has no 64-bit products. */
#include "str.h"
#include <string.h>

static inline unsigned le16(const unsigned char* p) { return p[0] | p[1] << 8; }
static inline unsigned le32(const unsigned char* p) { return le16(p) | le16(p + 2) << 16; }

StrSector Str_Parse(const unsigned char* s)
{
	enum { AUDIO_BIT = 4, STEREO = 1, HALF_RATE = 4, DEPTH_8 = 16 };
	StrSector r = {};
	const unsigned char* h = s + 8;
	r.kind = StrSector::NOTHING;
	if (s[2] & AUDIO_BIT)
	{
		if ((s[3] & (STEREO | DEPTH_8)) != STEREO) return r;
		r.kind = StrSector::AUDIO; r.rate = s[3] & HALF_RATE ? 18900 : 37800; r.data = h;
		return r;
	}
	if (le32(h) != 0x80010160) return r;
	r.chunk = le16(h + 4); r.chunks = le16(h + 6); r.frame = le32(h + 8); r.bytes = le32(h + 12);
	r.width = le16(h + 16); r.height = le16(h + 18); r.data = h + 32;
	if (r.chunks < 1 || r.chunks > STR_MAX_SECTORS || r.chunk >= r.chunks || (unsigned)r.bytes > (unsigned)r.chunks * STR_PAYLOAD ||
		r.width < 1 || r.width > STR_MAX_W || r.height < 1 || r.height > STR_MAX_H) return r;
	r.kind = StrSector::VIDEO;
	return r;
}

/* ------------------------------------------------------------------- codes */

static const unsigned char s_zigzag[64] = {
	0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
	35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63 };

static const unsigned char s_quant[64] = {
	2,  16, 19, 22, 26, 27, 29, 34, 16, 16, 22, 24, 27, 29, 34, 37, 19, 22, 26, 27, 29, 34, 34, 38, 22, 22, 26, 27, 29, 34, 37, 40,
	22, 26, 27, 29, 32, 35, 40, 48, 26, 27, 29, 32, 35, 40, 48, 58, 26, 27, 29, 34, 38, 46, 56, 69, 27, 29, 35, 38, 46, 56, 69, 83 };

/* Codes of a prefix, an index and a sign: 6 bits of zeros to skip, 10 of level. */
static const struct { unsigned char prefix, prefixBits, indexBits; unsigned short values[16]; } s_groups[] = {
	{ 3, 2, 0, { 0x0001 } },
	{ 3, 3, 0, { 0x0401 } },
	{ 2, 3, 1, { 0x0002, 0x0801 } },
	{ 3, 4, 1, { 0x1001, 0x0c01 } },
	{ 5, 5, 0, { 0x0003 } },
	{ 4, 5, 3, { 0x3401, 0x0006, 0x3001, 0x2c01, 0x0c02, 0x0403, 0x0005, 0x2801 } },
	{ 1, 4, 2, { 0x1c01, 0x1801, 0x0402, 0x1401 } },
	{ 1, 5, 2, { 0x0802, 0x2401, 0x0004, 0x2001 } },
	{ 1, 7, 3, { 0x4001, 0x1402, 0x0007, 0x0803, 0x0404, 0x3c01, 0x3801, 0x1002 } },
	{ 1, 8, 4, { 0x000b, 0x2002, 0x1003, 0x000a, 0x0804, 0x1c02, 0x5401, 0x5001, 0x0009, 0x4c01, 0x4801, 0x0405, 0x0c03, 0x0008, 0x1802, 0x4401 } },
	{ 1, 9, 4, { 0x2802, 0x2402, 0x1403, 0x0c04, 0x0805, 0x0407, 0x0406, 0x000f, 0x000e, 0x000d, 0x000c, 0x6801, 0x6401, 0x6001, 0x5c01, 0x5801 } },
	{ 1, 10, 4, { 0x001f, 0x001e, 0x001d, 0x001c, 0x001b, 0x001a, 0x0019, 0x0018, 0x0017, 0x0016, 0x0015, 0x0014, 0x0013, 0x0012, 0x0011, 0x0010 } },
	{ 1, 11, 4, { 0x0028, 0x0027, 0x0026, 0x0025, 0x0024, 0x0023, 0x0022, 0x0021, 0x0020, 0x040e, 0x040d, 0x040c, 0x040b, 0x040a, 0x0409, 0x0408 } },
	{ 1, 12, 4, { 0x0412, 0x0411, 0x0410, 0x040f, 0x1803, 0x4002, 0x3c02, 0x3802, 0x3402, 0x3002, 0x2c02, 0x7c01, 0x7801, 0x7401, 0x7001, 0x6c01 } } };

/* By the next 9 bits, and by the last 11 of the next 17 when 6 zeros come first. */
struct Code { short level; unsigned char skip, bits; };	/* bits: 0 if there's no such code */
enum { SHORT_BITS = 9, LONG_BITS = 17, LONG_ZEROS = 6, END = 255, ESCAPE = 254 };
static Code s_short[1 << SHORT_BITS], s_long[1 << (LONG_BITS - LONG_ZEROS)];

/* DC sizes by the next 8 bits: colour, then luma (MPEG-1's codes). */
static struct { unsigned char size, bits; } s_dc[2][256];

static void set_code(unsigned value, int bits, int level, int skip)
{
	const bool brief = bits <= SHORT_BITS;
	const int spare = (brief ? SHORT_BITS : LONG_BITS) - bits;
	const Code c = { (short)level, (unsigned char)skip, (unsigned char)bits };
	for (int i = 0; i < 1 << spare; i++) (brief ? s_short : s_long)[(value << spare) + i] = c;
}

static void build_tables()
{
	for (unsigned i = 0; i < sizeof(s_groups) / sizeof(s_groups[0]); i++)
		for (int j = 0; j < 1 << s_groups[i].indexBits; j++)
			for (int sign = 0; sign < 2; sign++)
			{
				const int v = s_groups[i].values[j], level = v & 1023;
				set_code(((s_groups[i].prefix << s_groups[i].indexBits) + j) * 2 + sign, s_groups[i].prefixBits + s_groups[i].indexBits + 1,
					sign ? -level : level, v >> 10);
			}
	set_code(2, 2, 0, END);
	set_code(0, 12, 0, END);
	set_code(1, 6, 0, ESCAPE);

	static const struct { unsigned char code, bits; } sizes[2][9] = {
		{ { 0, 2 }, { 1, 2 }, { 2, 2 }, { 6, 3 }, { 14, 4 }, { 30, 5 }, { 62, 6 }, { 126, 7 }, { 254, 8 } },
		{ { 4, 3 }, { 0, 2 }, { 1, 2 }, { 5, 3 }, { 6, 3 }, { 14, 4 }, { 30, 5 }, { 62, 6 }, { 126, 7 } } };
	for (int luma = 0; luma < 2; luma++)
		for (int size = 0; size < 9; size++)
		{
			const int spare = 8 - sizes[luma][size].bits;
			for (int i = 0; i < 1 << spare; i++)
			{
				s_dc[luma][(sizes[luma][size].code << spare) + i].size = size;
				s_dc[luma][(sizes[luma][size].code << spare) + i].bits = sizes[luma][size].bits;
			}
		}
}

/* The bitstream: 16-bit words, from their highest bit. */
struct Bits
{
	unsigned short words[STR_MAX_SECTORS * STR_PAYLOAD / 2 + 4];
	unsigned at, end;
};

static inline unsigned peek32(const Bits& b)
{
	const unsigned short* w = b.words + (b.at >> 4);
	const unsigned s = b.at & 15;
	return ((unsigned)w[0] << 16 | w[1]) << s | (unsigned)w[2] >> (16 - s);
}
static inline int sign10(unsigned v) { return (int)((v & 1023) ^ 512) - 512; }

/* ------------------------------------------------------------------ blocks */

/* The 8-point inverse DCT, 14 bits of fraction; no input over 1024 overflows either pass. */
static inline void idct8(const int* in, int step, int* s)
{
	enum { C1 = 16069, C2 = 15137, C3 = 13623, C4 = 11585, C5 = 9102, C6 = 6270, C7 = 3196 };
	const int i0 = in[0] * C4, i4 = in[4 * step] * C4, i2 = in[2 * step], i6 = in[6 * step];
	const int i1 = in[step], i3 = in[3 * step], i5 = in[5 * step], i7 = in[7 * step];
	const int a = i0 + i4, b = i0 - i4, c = i2 * C2 + i6 * C6, d = i2 * C6 - i6 * C2;
	const int e0 = a + c, e3 = a - c, e1 = b + d, e2 = b - d;
	const int o0 = i1 * C1 + i3 * C3 + i5 * C5 + i7 * C7, o1 = i1 * C3 - i3 * C7 - i5 * C1 - i7 * C5;
	const int o2 = i1 * C5 - i3 * C1 + i5 * C7 + i7 * C3, o3 = i1 * C7 - i3 * C5 + i5 * C3 - i7 * C1;
	s[0] = e0 + o0; s[7] = e0 - o0; s[1] = e1 + o1; s[6] = e1 - o1;
	s[2] = e2 + o2; s[5] = e2 - o2; s[3] = e3 + o3; s[4] = e3 - o3;
}

static bool decode_block(Bits& b, int quant, int dc, int* out)
{
	int c[64] = {}, k = 0;
	unsigned rows = 1;
	c[0] = dc * s_quant[0];
	for (;;)
	{
		if (b.at > b.end) return false;
		const unsigned next = peek32(b);
		const Code code = next >> (32 - LONG_ZEROS) ? s_short[next >> (32 - SHORT_BITS)] :
			s_long[next >> (32 - LONG_BITS)];
		if (!code.bits) return false;
		b.at += code.bits;
		if (code.skip == END) break;
		int level = code.level, skip = code.skip;
		if (skip == ESCAPE)
		{
			skip = next >> 20 & 63; level = sign10(next >> 10);
			b.at += 16;
		}
		k += skip + 1;
		if (k > 63) return false;
		const int at = s_zigzag[k], v = (level * s_quant[at] * quant + 4) / 8;
		c[at] = v > 1023 ? 1023 : v < -1024 ? -1024 : v;
		rows |= 1 << (at >> 3);
	}
	if (!k)
	{
		const int v = (c[0] + 4) >> 3;
		for (int i = 0; i < 64; i++) out[i] = v;
		return true;
	}
	int half[64] = {}, line[8];
	for (int y = 0; y < 8; y++)
	{
		if (!(rows >> y & 1)) continue;
		idct8(c + y * 8, 1, line);
		for (int x = 0; x < 8; x++) half[y * 8 + x] = (line[x] + (1 << 11)) >> 12;
	}
	for (int x = 0; x < 8; x++)
	{
		idct8(half + x, 8, line);
		for (int y = 0; y < 8; y++) out[y * 8 + x] = (line[y] + (1 << 17)) >> 18;
	}
	return true;
}

static inline unsigned char clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

bool Str_Decode(const unsigned char* data, int bytes, int width, int height, unsigned char* rgba)
{
	static Bits b;
	if (!s_dc[0][0].bits) build_tables();
	if (bytes < 8 || bytes > STR_MAX_SECTORS * STR_PAYLOAD) return false;
	const int quant = le16(data + 4), version = le16(data + 6);
	if (le16(data + 2) != 0x3800 || quant > 63 || (version != 2 && version != 3)) return false;
	b.at = 0; b.end = (bytes / 2 - 4) * 16;
	for (int i = 8; i + 1 < bytes; i += 2) b.words[i / 2 - 4] = le16(data + i);
	for (int i = 0; i < 4; i++) b.words[bytes / 2 - 4 + i] = 0;

	int last[3] = { 0, 0, 0 };		/* version 3's DC values: Cr, Cb, Y */
	for (int left = 0; left < width; left += 16)
		for (int top = 0; top < height; top += 16)
		{
			int blocks[6][64];		/* Cr, Cb, then 4 of Y */
			for (int i = 0; i < 6; i++)
			{
				const unsigned next = peek32(b);
				int dc;
				if (version == 2) { dc = sign10(next >> 22); b.at += 10; }
				else
				{
					const int plane = i < 2 ? i : 2, bits = s_dc[i >= 2][next >> 24].bits, size = s_dc[i >= 2][next >> 24].size;
					if (!bits) return false;
					if (size)
					{
						int v = next << bits >> (32 - size);
						if (!(v >> (size - 1))) v -= (1 << size) - 1;
						last[plane] += v * 4;
					}
					b.at += bits + size;
					dc = sign10(last[plane]);
				}
				if (!decode_block(b, quant, dc, blocks[i])) return false;
			}
			for (int y = 0; y < 16 && top + y < height; y++)
			{
				unsigned char* to = rgba + ((top + y) * width + left) * 4;
				const int* luma = blocks[2 + (y >> 3) * 2] + (y & 7) * 8;
				const int* cr = blocks[0] + (y >> 1) * 8, *cb = blocks[1] + (y >> 1) * 8;
				for (int x = 0; x < 16 && left + x < width; x++, to += 4)
				{
					const int l = luma[(x & 7) + (x >> 3) * 64] + 128, r = cr[x >> 1], u = cb[x >> 1];
					to[0] = clamp8(l + ((91881 * r + 32768) >> 16));
					to[1] = clamp8(l - ((22554 * u + 46802 * r + 32768) >> 16));
					to[2] = clamp8(l + ((116130 * u + 32768) >> 16));
					to[3] = 255;
				}
			}
		}
	return true;
}

/* ------------------------------------------------------------------- sound */

void Xa_Decode(const unsigned char* data, short* out, int* history)
{
	static const int K0[4] = { 0, 60, 115, 98 }, K1[4] = { 0, 0, -52, -55 };
	for (int group = 0; group < 18; group++, data += 128)
		for (int unit = 0; unit < 4; unit++, out += 56)
			for (int c = 0; c < 2; c++)
			{
				const int param = data[4 + unit * 2 + c], shift = param & 15, filter = param >> 4 & 3;
				int old = history[c * 2], older = history[c * 2 + 1];
				for (int i = 0; i < 28; i++)
				{
					const int nibble = data[16 + unit + i * 4] >> c * 4 & 15;
					int v = (((nibble ^ 8) - 8) * 4096 >> shift) + (old * K0[filter] >> 6) + (older * K1[filter] >> 6);
					v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
					older = old; old = v;
					out[i * 2 + c] = v;
				}
				history[c * 2] = old; history[c * 2 + 1] = older;
			}
}
