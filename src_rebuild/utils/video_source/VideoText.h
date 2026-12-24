#ifndef VIDEOTEXT_H
#define VIDEOTEXT_H

void InitFMVFont();

// filename: in the game's data folder; NULL for no subtitles
void InitSubtitles(char* filename);
void DisplaySubtitles(int frame_number);

void InitCredits(const char* filename);
void DisplayCredits(int frame_number);
void FreeCredits();

#endif // VIDEOTEXT_H
