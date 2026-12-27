/* The options' controller pages, for an Xbox 360 controller (page.cpp). */
#pragma once

enum { PAGE_SIZE = 393216 };	/* CARCONT.RAW and TANCONT.RAW */

/* Page 0, driving, or 1, on foot, as a file like those two, from those two.
 * False if they are not a known disc's: the picture is to be shown as it is. */
bool Page_Make(int page, unsigned char* car, unsigned char* tanner, unsigned char* out);

/* What pack() of page_art.py made. */
void Page_Unpack(const unsigned char* in, unsigned char* out, int size);
