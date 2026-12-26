/* The game's files made from the player's two disc images, at the first start.
 * Shared by the console (port/xbox360/prepare_xenon.cpp) and the PC test
 * (port/tests/prepare_test.cpp); same files as port/tools/prepare.py makes. */
#ifndef PORT_PREPARE_H
#define PORT_PREPARE_H

#include <string>

enum PrepareResult
{
	PREPARE_READY,	/* the game's files are there */
	PREPARE_DONE,	/* they have just been made */
	PREPARE_FAILED	/* title and body tell the player why */
};

struct Prepare
{
	std::string root;	/* folder of default.xex, with its last slash */
	bool french;		/* language of the messages */
	/* Called for every megabyte or so; done and total in sectors. */
	void (*progress)(const Prepare& p, unsigned done, unsigned total);
	void (*log)(const char* text);

	std::string title, body;	/* for the screen: of the work, or of what went wrong */
	std::string summary;		/* for the log, once done */
};

PrepareResult Prepare_Run(Prepare& p);

#endif
