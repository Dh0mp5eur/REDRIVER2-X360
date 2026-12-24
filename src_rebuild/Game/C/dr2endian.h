#ifndef DR2ENDIAN_H
#define DR2ENDIAN_H

// Game files are little-endian. Big-endian hosts (Xbox 360) swap them in place,
// once, right after loading; on little-endian hosts all of this compiles away.
//
// SwapLEFields() walks 'count' records described by a layout string:
//   'b' one byte (kept), 'h' 16 bits, 'i' 32 bits, any other char is ignored.
// e.g. SwapLEFields(ptr, n, "hhhh ii");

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

#else

#define SwapLE16(data, count)				((void)0)
#define SwapLE32(data, count)				((void)0)
#define SwapLEFields(data, count, layout)	((void)0)

#endif

#endif
