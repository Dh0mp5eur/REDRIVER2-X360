#include "fs.h"

#include <string.h>
#include <assert.h>

#ifdef _WIN32

#include <direct.h>
#include <wtypes.h>

#define HOME_ENV "USERPROFILE"

static void fix_slashes(char* pathbuff)
{
    while (*pathbuff)
    {
        if (*pathbuff == '/') // make windows-style path
            *pathbuff = '\\';
        pathbuff++;
    }
}

#elif defined (__unix__)

#include <sys/stat.h>
#include <glob.h>		// glob(), globfree()
#include <malloc.h>

static void fix_slashes(char* pathbuff)
{
    while (*pathbuff)
    {
        if (*pathbuff == '\\') // make unix-style path
            *pathbuff = '/';
        pathbuff++;
    }
}
#endif

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

extern char gDataFolder[32];
extern int gUserLanguage;

/* A language may have files of its own, in the data folder's FR and so on, laid out as
 * the others. FILES.TXT there names them, one a line, sorted: port/tools/language_pack.py. */
static int compare_names(const void* a, const void* b) { return strcmp(*(const char* const*)a, *(const char* const*)b); }

static void use_language(char* path)
{
    static const char* const folders[] = { 0, "IT", "GE", "FR", "SP" };
    enum { MOST = 256 };
    static char list[8192];
    static const char* names[MOST];
    static int language, count;

    if (gUserLanguage <= 0 || gUserLanguage >= 5) return;
    const char* folder = folders[gUserLanguage];
    char start[40];
    strcpy(start, gDataFolder);
    fix_slashes(start);
    const int root = strlen(start);

    if (language != gUserLanguage)
    {
        char name[64];
        language = gUserLanguage;
        count = 0;
        sprintf(name, "%s%s/FILES.TXT", gDataFolder, folder);
        fix_slashes(name);
        if (FILE* f = fopen(name, "rb"))
        {
            list[fread(list, 1, sizeof(list) - 1, f)] = 0;
            fclose(f);
            for (char* n = strtok(list, "\r\n"); n && count < MOST; n = strtok(0, "\r\n")) names[count++] = n;
            qsort(names, count, sizeof(names[0]), compare_names);
        }
    }
    if (!count || strncmp(path, start, root)) return;

    char wanted[256];
    int i = 0;
    for (const char* c = path + root; *c; c++, i++)
    {
        if (i == sizeof(wanted) - 1) return;
        wanted[i] = *c == '\\' ? '/' : *c;
    }
    wanted[i] = 0;
    const char* key = wanted;
    if (!bsearch(&key, names, count, sizeof(names[0]), compare_names)) return;
    memmove(path + root + 3, path + root, i + 1);
    memcpy(path + root, folder, 2);
    path[root + 2] = '/';
    fix_slashes(path);
}

/* The path of a game file, for this system and in the player's language. */
void FS_FixPathSlashes(char* pathbuff)
{
    fix_slashes(pathbuff);
    use_language(pathbuff);
}

struct FS_FINDDATA
{
    char* wildcard;

#ifdef _WIN32
    WIN32_FIND_DATAA	wfd;
    HANDLE				fileHandle;
#else
    glob_t				gl;
    int					index;
    int					pathlen;
#endif // _WIN32
};

char* strreplace(char** str, char* dst, char* replace)
{
	char* start, * tmp;
	int n;

	if ((start = strstr(*str, dst)) == 0) 
		return(0);

	n = (start - *str) + strlen(start + strlen(dst)) + strlen(replace) + 1;

	tmp = (char*)malloc(n);

	// left part
	strncpy(tmp, *str, start - *str);

	// replace (mid) part
	strcpy(tmp + (start - *str), replace);

	// right part
	strcat(tmp, start + strlen(dst));

	free(*str);

	*str = tmp;

	return tmp;
}

// opens directory for search props
const char* FS_FindFirst(const char* wildcard, FS_FINDDATA** findData)
{
	assert(findData != nullptr);

	if (findData == nullptr)
		return nullptr;

	FS_FINDDATA* newFind = new FS_FINDDATA;
	*findData = newFind;

	newFind->wildcard = (char*)malloc(strlen(wildcard) + 1);
	strcpy(newFind->wildcard, wildcard);
	FS_FixPathSlashes(newFind->wildcard);

#ifndef _WIN32
	strreplace(&newFind->wildcard, "*.*", "*");
#endif

#ifdef _WIN32
	newFind->fileHandle = ::FindFirstFileA(newFind->wildcard, &newFind->wfd);

	if (newFind->fileHandle != INVALID_HANDLE_VALUE)
		return newFind->wfd.cFileName;
#else // POSIX
	newFind->index = -1;

	if (glob(newFind->wildcard, 0, NULL, &newFind->gl) == 0 && newFind->gl.gl_pathc > 0)
	{
		newFind->pathlen = strchr(newFind->wildcard, '.') - newFind->wildcard - 1;
		newFind->index = 0;
		return newFind->gl.gl_pathv[newFind->index] + newFind->pathlen;
	}
#endif // _WIN32

	// delete if no luck
	FS_FindClose(newFind);
	*findData = NULL;

	return nullptr;
}

const char* FS_FindNext(FS_FINDDATA* findData)
{
	if (!findData)
		return nullptr;

#ifdef _WIN32
	if (!::FindNextFileA(findData->fileHandle, &findData->wfd))
		return nullptr;
#else
	findData->index++;
	if (findData->index < 0 || findData->index >= findData->gl.gl_pathc)
		return nullptr;
#endif // _WIN32

#ifdef _WIN32
	return findData->wfd.cFileName;
#else
	return findData->gl.gl_pathv[findData->index] + findData->pathlen;
#endif // _WIN32
}

void FS_FindClose(FS_FINDDATA* findData)
{
	if (!findData)
		return;

#ifdef _WIN32
	if(findData->fileHandle = INVALID_HANDLE_VALUE)
		FindClose(findData->fileHandle);
#else
	if (findData->index >= 0)
		globfree(&findData->gl);
#endif // _WIN32
	delete findData;
}

bool FS_FindIsDirectory(FS_FINDDATA* findData)
{
	if (!findData)
		return false;

#ifdef _WIN32
	return (findData->wfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
#else
	struct stat st;

	if (stat(findData->gl.gl_pathv[findData->index], &st) == 0)
	{
		return (st.st_mode & S_IFDIR) > 0;
	}

	return false;
#endif // _WIN32
}