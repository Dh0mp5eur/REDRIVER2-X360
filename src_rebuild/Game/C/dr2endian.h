#ifndef DR2ENDIAN_H
#define DR2ENDIAN_H

// Game files are little-endian. Big-endian hosts (Xbox 360) swap them in place,
// once, right after loading; on little-endian hosts all of this compiles away.
//
// SwapLEFields() walks 'count' records described by a layout string:
//   'b' one byte (kept), 'h' 16 bits, 'i' 32 bits, any other char is ignored.
// e.g. SwapLEFields(ptr, n, "hhhh ii");
//
// GetLE16/32 and SetLE16/32 access a PSX word made of smaller fields (r,g,b,code
// or u,v) whatever the host byte order. SetPrimUV writes u,v bytes + one u_short.
//
// Pixels and CLUTs passed to LoadImage/StoreImage stay little-endian in memory,
// as in the files: do NOT swap them.

// load a packed colour held in an integer variable to GTE RGB register
#define gte_ldrgbv(value)	{ MTC2((u_int)(value), 6); }

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__

inline void SwapLE16(void* data, int count)
{
	unsigned char* p = (unsigned char*)data;

	for (; count > 0; count--, p += 2)
	{
		unsigned char t = p[0]; p[0] = p[1]; p[1] = t;
	}
}

inline void SwapLE32(void* data, int count)
{
	unsigned char* p = (unsigned char*)data;

	for (; count > 0; count--, p += 4)
	{
		unsigned char t = p[0]; p[0] = p[3]; p[3] = t;
		t = p[1]; p[1] = p[2]; p[2] = t;
	}
}

inline void SwapLEFields(void* data, int count, const char* layout)
{
	unsigned char* p = (unsigned char*)data;

	for (; count > 0; count--)
	{
		for (const char* f = layout; *f; f++)
		{
			if (*f == 'b') p += 1;
			else if (*f == 'h') { SwapLE16(p, 1); p += 2; }
			else if (*f == 'i') { SwapLE32(p, 1); p += 4; }
		}
	}
}

inline unsigned int GetLE16(const void* data)
{
	const unsigned char* p = (const unsigned char*)data;
	return p[0] | p[1] << 8;
}

inline unsigned int GetLE32(const void* data)
{
	return __builtin_bswap32(*(const unsigned int*)data);
}

inline void SetLE16(void* data, unsigned int value)
{
	unsigned char* p = (unsigned char*)data;
	p[0] = value; p[1] = value >> 8;
}

inline void SetLE32(void* data, unsigned int value)
{
	*(unsigned int*)data = __builtin_bswap32(value);
}

inline void SetPrimUV(void* data, unsigned int value)
{
	SetLE16(data, value);
	((unsigned short*)data)[1] = value >> 16;
}

#else

#define GetLE16(data)						((unsigned int)*(const unsigned short*)(data))
#define GetLE32(data)						(*(const unsigned int*)(data))
#define SetLE16(data, value)				(*(unsigned short*)(data) = (value))
#define SetLE32(data, value)				(*(unsigned int*)(data) = (value))
#define SetPrimUV(data, value)				(*(unsigned int*)(data) = (value))

#define SwapLE16(data, count)				((void)0)
#define SwapLE32(data, count)				((void)0)
#define SwapLEFields(data, count, layout)	((void)0)

#endif

#endif
