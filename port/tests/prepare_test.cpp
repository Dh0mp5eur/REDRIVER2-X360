/* The console's preparation (port/prepare) on a folder of this PC; see prepare.sh.
 * Usage: prepare-test FOLDER [en|fr]. Exit: 0 ready, 1 failed, 2 done.
 * PREPARE_STOP=n: dies at the nth progress report, as when the power goes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../prepare/prepare.h"

static int s_reports, s_stop;

static void progress(const Prepare&, unsigned done, unsigned total)
{
	static unsigned last;
	if (done < last || done > total) { printf("progress goes from %u to %u of %u\n", last, done, total); exit(3); }
	last = done;
	if (++s_reports == s_stop) { fflush(stdout); _exit(9); }
}
static void log(const char* text) { puts(text); }

int main(int argc, char** argv)
{
	if (argc < 2) return 3;
	Prepare p;
	p.root = std::string(argv[1]) + "/";
	p.french = argc > 2 && !strcmp(argv[2], "fr");
	p.progress = progress;
	p.log = log;
	if (const char* stop = getenv("PREPARE_STOP")) s_stop = atoi(stop);
	const PrepareResult result = Prepare_Run(p);
	if (result == PREPARE_FAILED) printf("== %s\n%s\n", p.title.c_str(), p.body.c_str());
	if (result == PREPARE_DONE) printf("%s, %d reports\n", p.summary.c_str(), s_reports);
	return result == PREPARE_READY ? 0 : result == PREPARE_DONE ? 2 : 1;
}
