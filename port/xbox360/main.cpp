// Step 3 of the Xbox 360 port: a first default.xex that only writes a log
// (default.log, beside the .xex). It checks what the game port relies on, so
// that one run on the console tells whether the toolchain's output is usable.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/splash.h"
#include "xsdk/system.h"

#include "C/dr2endian.h"

static unsigned passed, failed;

static void check(const char* name, bool ok)
{
	xsdk_log_write("%s: %s", ok ? "PASS" : "FAIL", name);
	ok ? passed++ : failed++;
}

static void checkHost()
{
	const volatile uint32_t word = 0x01020304;
	check("big-endian CPU", *(const volatile unsigned char*)&word == 1);
	check("32-bit pointers", sizeof(void*) == 4);

	volatile char c = (char)0xFF;
	check("char is signed, as the game assumes", c < 0);

	// The same helpers the game uses to convert its files.
	static const unsigned char file[8] = { 0x34, 0x12, 0x78, 0x56, 0xEF, 0xBE, 0xAD, 0xDE };
	uint32_t data[2];
	memcpy(data, file, sizeof data);
	SwapLEFields(data, 1, "hhi");
	const unsigned short* h = (const unsigned short*)data;
	check("little-endian file data converted", h[0] == 0x1234 && h[1] == 0x5678 && data[1] == 0xDEADBEEF);
}

// Writing beside the .xex is what saves will need.
static void checkWrite()
{
	static const char path[] = "game:\\write_test.tmp";
	static const char text[] = "redriver2";
	char back[sizeof text] = { 0 };

	FILE* f = fopen(path, "wb");
	bool ok = f && fwrite(text, 1, sizeof text, f) == sizeof text;
	if (f) ok = fclose(f) == 0 && ok;

	f = fopen(path, "rb");
	ok = f && fread(back, 1, sizeof back, f) == sizeof back && ok;
	if (f) fclose(f);

	check("write and read back a file beside the .xex", ok && !memcmp(text, back, sizeof text));
	remove(path);
}

// The game data is optional for this test: it is reported, never a failure.
static void reportGameData()
{
	static const char* const files[] = {
		"game:\\DRIVER2\\FRONTEND.BIN",
		"game:\\DRIVER2\\LEVELS\\CHICAGO.LEV",
		"game:\\DRIVER2\\LEVELS\\HAVANA.LEV",
		"game:\\DRIVER2\\LEVELS\\VEGAS.LEV",
		"game:\\DRIVER2\\LEVELS\\RIO.LEV",
	};

	for (unsigned i = 0; i < sizeof files / sizeof files[0]; i++)
	{
		struct stat st;
		FILE* f = fopen(files[i], "rb");
		uint32_t first = 0;

		if (!f || stat(files[i], &st) != 0 || fread(&first, 1, 4, f) != 4)
			xsdk_log_write("data: %s not found", files[i]);
		else
		{
			SwapLE32(&first, 1);
			xsdk_log_write("data: %s, %lu bytes, first word %08lX", files[i],
				(unsigned long)st.st_size, (unsigned long)first);
		}

		if (f) fclose(f);
	}
}

int main()
{
	xsdk_log_write("redriver2-360: step 3 test, built " __DATE__ " " __TIME__);
	xsdk_log_write("console language %u, country %u",
		(unsigned)xsdk_system_language(), (unsigned)xsdk_system_country());

	checkHost();
	checkWrite();
	reportGameData();
	printf("stdio: printf reaches the log\n");
	fflush(stdout);

	xsdk_log_write("checks: %u passed, %u failed", passed, failed);

	// Something to see on screen; the console then goes back to the dashboard.
	const NTSTATUS status = xsdk_splash_show(3000);
	if (!NT_SUCCESS(status))
		xsdk_log_write("xsdk_splash_show failed: 0x%08X", (unsigned)status);
	else
		sleep(3);

	return failed ? 1 : 0;
}
