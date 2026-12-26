/* See prepare.h. port/tools/extract_disc.py, extract_xa.py and prepare.py do
 * the same on a PC; port/tests/prepare.sh compares the results.
 *
 * Nothing is lost if it stops at any moment, and the next start goes on:
 * - DRIVER2/prepare.tmp is there as long as files are missing;
 * - a file is written as NAME.part, and gets its name once complete;
 * - prepare.tmp becomes prepare.end when all are there; only then do the two
 *   images go, then prepare.end. */
#include "prepare.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include <vector>

#ifndef O_BINARY
#define O_BINARY 0
#endif

/* For the test of a drive that fills up all the same. */
#ifndef PREPARE_NO_CHECK
#define PREPARE_NO_CHECK 0
#endif

namespace {

enum { SECTOR = 2352, DATA = 24, DATA_BYTES = 2048 };
const unsigned CHUNK = 448;	/* sectors, about 1 MB */
typedef std::vector<unsigned char> Bytes;

struct Entry { std::string path; unsigned lba, bytes; unsigned sectors() const { return (bytes + DATA_BYTES - 1) / DATA_BYTES; } };

struct Disc
{
	std::string name;			/* of the .bin in the folder */
	int version, number;		/* in s_versions; 1 or 2 */
	std::vector<Entry> files;	/* what is in DRIVER2/, movies and voices included */
};

/* name: also in the mark of a work begun, so it stays as it is. The French adjective, for one disc and for two. */
const struct { const char *name, *nom, *noms; bool english; } s_versions[] = {
	{ "English", "anglais", "anglais", true }, { "French", "français", "français", false },
	{ "German", "allemand", "allemands", false }, { "Italian", "italien", "italiens", false },
	{ "Spanish", "espagnol", "espagnols", false }, { "American", "américain", "américains", true } };
enum { VERSIONS = sizeof(s_versions) / sizeof(s_versions[0]) };

const struct { const char* serial; int version, number; } s_serials[] = {
	{ "SLES_029.93", 0, 1 }, { "SLES_129.93", 0, 2 }, { "SLES_029.94", 1, 1 }, { "SLES_129.94", 1, 2 },
	{ "SLES_029.95", 2, 1 }, { "SLES_129.95", 2, 2 }, { "SLES_029.96", 3, 1 }, { "SLES_129.96", 3, 2 },
	{ "SLES_029.97", 4, 1 }, { "SLES_129.97", 4, 2 }, { "SLUS_011.61", 5, 1 }, { "SLUS_013.18", 5, 2 } };
enum { SERIALS = sizeof(s_serials) / sizeof(s_serials[0]) };

std::string format(const char* fmt, ...)
{
	char text[1024];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(text, sizeof(text), fmt, ap);
	va_end(ap);
	return text;
}

bool ends_with(const std::string& s, const char* end)	/* any case */
{
	const size_t n = strlen(end);
	if (s.size() < n) return false;
	for (size_t i = 0; i < n; i++)
	{
		char a = s[s.size() - n + i], b = end[i];
		if (a >= 'a' && a <= 'z') a -= 32;
		if (b >= 'a' && b <= 'z') b -= 32;
		if (a != b) return false;
	}
	return true;
}

/* The size of a file, or -1. */
long long file_size(const std::string& path)
{
	struct stat info;
	return stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode) ? (long long)info.st_size : -1;
}

unsigned read32(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
void write32(unsigned char* p, unsigned v) { for (int i = 0; i < 4; i++) p[i] = v >> 8 * i; }

/* ------------------------------------------------------------------ images */

struct Image
{
	int fd;
	Image(const std::string& path) : fd(open(path.c_str(), O_RDONLY | O_BINARY)) {}
	~Image() { if (fd >= 0) close(fd); }

	/* Whole sectors; each must be where its own header says, so that a hole in the copy is seen. */
	bool read(unsigned lba, unsigned count, unsigned char* to)
	{
		static const unsigned char sync[12] = { 0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0 };
		if (fd < 0 || lseek(fd, (off_t)lba * SECTOR, SEEK_SET) < 0) return false;
		for (size_t got = 0, want = (size_t)count * SECTOR; got < want;)
		{
			const ssize_t n = ::read(fd, to + got, want - got);
			if (n <= 0) return false;
			got += n;
		}
		for (unsigned i = 0; i < count; i++, to += SECTOR)
		{
			const unsigned at = lba + i + 150, msf[3] = { at / 4500, at / 75 % 60, at % 75 };
			if (memcmp(to, sync, 12) || to[15] != 2) return false;
			for (int k = 0; k < 3; k++) if (to[12 + k] != (msf[k] / 10 << 4 | msf[k] % 10)) return false;
		}
		return true;
	}

	bool data(unsigned lba, unsigned bytes, Bytes& out)
	{
		unsigned char sector[SECTOR];
		out.clear();
		for (; out.size() < bytes; lba++)
		{
			if (!read(lba, 1, sector)) return false;
			const size_t left = bytes - out.size();
			out.insert(out.end(), sector + DATA, sector + DATA + (left < DATA_BYTES ? left : (size_t)DATA_BYTES));
		}
		return true;
	}
};

/* Adds the files of a folder and of those in it. */
bool list_folder(Image& image, unsigned lba, unsigned bytes, const std::string& prefix, int depth, std::vector<Entry>& files)
{
	Bytes d;
	if (depth > 8 || bytes > 1 << 20 || !image.data(lba, bytes, d)) return false;
	for (size_t pos = 0; pos < d.size();)
	{
		const unsigned length = d[pos];
		if (!length) { pos = (pos / DATA_BYTES + 1) * DATA_BYTES; continue; }	/* records never cross a sector */
		if (length < 34 || pos + length > d.size() || 33u + d[pos + 32] > length) return false;
		const unsigned char* rec = &d[pos];
		pos += length;
		if (rec[32] == 1 && rec[33] < 2) continue;	/* the folder itself, its parent */
		std::string name((const char*)rec + 33, rec[32]);
		name = name.substr(0, name.find(';'));
		if (name.empty() || name[0] == '.') return false;
		for (size_t i = 0; i < name.size(); i++)
		{
			const char c = name[i];
			if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || strchr("_.[]-", c))) return false;
		}
		const Entry e = { prefix + name, read32(rec + 2), read32(rec + 10) };
		if (!(rec[25] & 2)) files.push_back(e);
		else if (!list_folder(image, e.lba, e.bytes, e.path + "/", depth + 1, files)) return false;
	}
	return true;
}

enum Identity { DISC_OK, DISC_NOT_RAW, DISC_OTHER, DISC_DAMAGED, DISC_SHORT };

/* serial: what the disc is, when it isn't one of s_serials. */
Identity identify(const std::string& root, Disc& disc, std::string& serial)
{
	const long long size = file_size(root + disc.name);
	Image image(root + disc.name);
	unsigned char start[12];
	if (image.fd < 0 || ::read(image.fd, start, 12) != 12 || start[0] || start[1] != 255 || start[10] != 255 || start[11]) return DISC_NOT_RAW;
	Bytes d;
	std::vector<Entry> all;
	disc.number = 0;
	if (!image.data(16, DATA_BYTES, d) || memcmp(&d[1], "CD001", 5)) return size < 17 * SECTOR ? DISC_SHORT : DISC_NOT_RAW;
	const unsigned root_lba = read32(&d[158]), root_bytes = read32(&d[166]);
	/* The end of the last file may be missing, and folders too. */
	if (size < (long long)(root_lba + (root_bytes + DATA_BYTES - 1) / DATA_BYTES) * SECTOR) return DISC_SHORT;
	const bool listed = list_folder(image, root_lba, root_bytes, "", 0, all);
	unsigned end = 0;
	const Entry* boot = 0;
	for (size_t i = 0; i < all.size(); i++)
	{
		if (all[i].path == "SYSTEM.CNF") boot = &all[i];
		if (all[i].lba + all[i].sectors() > end) end = all[i].lba + all[i].sectors();
	}
	if (boot && boot->bytes < 4096 && image.data(boot->lba, boot->bytes, d))
	{
		std::string text(d.begin(), d.end());
		for (size_t i = 0; i < text.size(); i++) if (text[i] >= 'a' && text[i] <= 'z') text[i] -= 32;
		for (int i = 0; i < SERIALS; i++) if (text.find(s_serials[i].serial) != std::string::npos)
			disc.version = s_serials[i].version, disc.number = s_serials[i].number;
		if (!disc.number)
		{
			size_t at = text.find("CDROM:");
			if (at != std::string::npos)
			{
				at += 6;
				while (at < text.size() && text[at] == '\\') at++;
				serial = text.substr(at, 11);
				for (size_t i = 0; i < serial.size(); i++) if (serial[i] < 32 || serial[i] > 126) serial.resize(i);
			}
			return DISC_OTHER;
		}
	}
	else if (listed && !boot) return DISC_OTHER;
	if (size < (long long)end * SECTOR) return DISC_SHORT;
	if (!listed || !disc.number) return DISC_DAMAGED;
	for (size_t i = 0; i < all.size(); i++) if (all[i].path.compare(0, 8, "DRIVER2/") == 0) disc.files.push_back(all[i]);
	return DISC_OK;
}

/* -------------------------------------------------------------------- work */

enum Outcome { WORK_OK, WORK_READ, WORK_WRITE };

struct Work
{
	Prepare& p;
	unsigned done, total, written;
	unsigned long long bytes;
	std::string where;	/* the file it was at */
	int error;
	Bytes chunk, part;

	Work(Prepare& prepare) : p(prepare), done(0), total(0), written(0), bytes(0), error(0), chunk(CHUNK * SECTOR) {}
	void step(unsigned sectors) { done += sectors; p.progress(p, done, total); }

	Outcome fail(Outcome what, int fd, const std::string& unfinished)
	{
		error = errno;
		if (fd >= 0) close(fd);
		if (!unfinished.empty()) unlink(unfinished.c_str());
		return what;
	}
};

void make_folders(const std::string& root, const std::string& path)
{
	for (size_t at = path.find('/'); at != std::string::npos; at = path.find('/', at + 1))
		mkdir((root + path.substr(0, at)).c_str(), 0777);
}

bool write_all(int fd, const unsigned char* from, size_t bytes)
{
	while (bytes)
	{
		const size_t want = bytes < 1 << 20 ? bytes : 1 << 20;
		errno = 0;
		const ssize_t n = write(fd, from, want);
		if (n <= 0) { if (!errno) errno = ENOSPC; return false; }
		from += n; bytes -= n;
	}
	return true;
}

/* A new file under a name of its own, on the drive before it gets the real one. */
struct Output
{
	std::string path, part;
	int fd;
	Output(const std::string& to) : path(to), part(to + ".part"), fd(open(part.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0666)) {}
	bool finish()
	{
		if (fsync(fd) != 0) return false;
		const int closed = close(fd);
		fd = -1;
		return closed == 0 && rename(part.c_str(), path.c_str()) == 0;
	}
};

bool is_voices(const Entry& e) { return ends_with(e.path, ".XA"); }
unsigned out_bytes(const Entry& e) { return ends_with(e.path, ".STR") ? e.sectors() * (SECTOR - 16) : e.bytes; }

/* Movies keep their sectors less sync and header, 2336 bytes each; other files are their data. */
Outcome extract(Work& w, Image& image, const Entry& e)
{
	const std::string path = w.p.root + e.path;
	const bool movie = ends_with(e.path, ".STR");
	w.where = e.path;
	if (file_size(path) == (long long)out_bytes(e)) { w.step(e.sectors()); return WORK_OK; }
	make_folders(w.p.root, e.path);
	Output out(path);
	if (out.fd < 0) return w.fail(WORK_WRITE, -1, "");
	const unsigned skip = movie ? 16 : DATA, keep = movie ? SECTOR - 16 : DATA_BYTES;
	unsigned left = out_bytes(e);
	for (unsigned at = 0; at < e.sectors();)
	{
		const unsigned count = e.sectors() - at < CHUNK ? e.sectors() - at : CHUNK;
		if (!image.read(e.lba + at, count, &w.chunk[0])) return w.fail(WORK_READ, out.fd, out.part);
		unsigned n = 0;
		for (unsigned i = 0; i < count; i++)
		{
			const unsigned take = left < keep ? left : keep;
			memmove(&w.chunk[n], &w.chunk[i * SECTOR + skip], take);
			n += take; left -= take;
		}
		if (!write_all(out.fd, &w.chunk[0], n)) return w.fail(WORK_WRITE, out.fd, out.part);
		at += count;
		w.step(count);
	}
	if (!out.finish()) return w.fail(WORK_WRITE, out.fd, out.part);
	w.written++; w.bytes += out_bytes(e);
	return WORK_OK;
}

/* One 4-bit stereo sector to 16-bit little-endian samples, left and right in turn. */
void decode_sector(const unsigned char* sector, int old[2][2], Bytes& out)
{
	static const int k0[] = { 0, 60, 115, 98, 122 }, k1[] = { 0, 0, -52, -55, -60 };
	for (int g = 0; g < 18; g++)
	{
		const unsigned char* group = sector + DATA + g * 128;
		for (int unit = 0; unit < 8; unit += 2)
		{
			const size_t to = out.size();
			out.resize(to + 28 * 4);
			for (int c = 0; c < 2; c++)
			{
				const int param = group[4 + unit + c], shift = param & 15, k = param >> 4 > 4 ? 4 : param >> 4;
				int a = old[c][0], b = old[c][1];
				for (int i = 0; i < 28; i++)
				{
					const int byte = group[16 + unit / 2 + 4 * i], nibble = c ? byte >> 4 : byte & 15;
					int v = (((nibble ^ 8) - 8) * 4096 >> shift) + (a * k0[k] >> 6) + (b * k1[k] >> 6);
					v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
					b = a; a = v;
					out[to + 4 * i + 2 * c] = v & 255;
					out[to + 4 * i + 2 * c + 1] = v >> 8 & 255;
				}
				old[c][0] = a; old[c][1] = b;
			}
		}
	}
}

/* The voices of the cutscenes, XABNK0n.XA: a .wav for each channel, 37.8 kHz stereo, as the game opens them. */
Outcome extract_voices(Work& w, Image& image, const Entry& e)
{
	enum { WAV_BYTES = 18 * 4 * 28 * 4 };	/* of a sector */
	w.where = e.path;
	Bytes all((size_t)e.sectors() * SECTOR), pcm;
	for (unsigned at = 0; at < e.sectors(); at += CHUNK)
		if (!image.read(e.lba + at, e.sectors() - at < CHUNK ? e.sectors() - at : CHUNK, &all[(size_t)at * SECTOR])) return w.fail(WORK_READ, -1, "");
	std::vector<unsigned> channels[256];
	for (unsigned i = 0; i < e.sectors(); i++)
	{
		const unsigned char* s = &all[(size_t)i * SECTOR];
		if (!(s[18] & 4)) continue;	/* not sound */
		if (s[19] != 1) return w.fail(WORK_READ, -1, "");
		channels[s[17]].push_back(i);
	}
	make_folders(w.p.root, e.path);
	for (int channel = 0; channel < 256; channel++)
	{
		const std::vector<unsigned>& sectors = channels[channel];
		if (sectors.empty()) continue;
		const std::string path = w.p.root + e.path + format("[%d].wav", channel);
		const unsigned bytes = sectors.size() * WAV_BYTES;
		if (file_size(path) == (long long)bytes + 44) continue;
		Output out(path);
		if (out.fd < 0) return w.fail(WORK_WRITE, -1, "");
		pcm.assign(44, 0);
		memcpy(&pcm[0], "RIFF", 4); write32(&pcm[4], bytes + 36);
		memcpy(&pcm[8], "WAVEfmt ", 8); write32(&pcm[16], 16);
		write32(&pcm[20], 1 | 2 << 16);		/* PCM, two channels */
		write32(&pcm[24], 37800); write32(&pcm[28], 151200);
		write32(&pcm[32], 4 | 16 << 16);
		memcpy(&pcm[36], "data", 4); write32(&pcm[40], bytes);
		pcm.reserve(44 + bytes);
		int old[2][2] = {};
		for (size_t i = 0; i < sectors.size(); i++) decode_sector(&all[(size_t)sectors[i] * SECTOR], old, pcm);
		if (!write_all(out.fd, &pcm[0], pcm.size()) || !out.finish()) return w.fail(WORK_WRITE, out.fd, out.part);
		w.written++; w.bytes += pcm.size();
		w.p.progress(w.p, w.done, w.total);
	}
	w.step(e.sectors());
	return WORK_OK;
}

/* ---------------------------------------------------------------- the whole */

const char* const WORKING = "DRIVER2/prepare.tmp";
const char* const FINISHED = "DRIVER2/prepare.end";

PrepareResult fail(Prepare& p, const char* title, const char* titre, const std::string& body, const std::string& corps)
{
	p.title = p.french ? titre : title;
	p.body = p.french ? corps : body;
	p.log(("[prepare] failed: " + p.body).c_str());
	return PREPARE_FAILED;
}

std::vector<std::string> images_in(const std::string& root)
{
	std::vector<std::string> names;
	if (DIR* dir = opendir(root.c_str()))
	{
		while (dirent* entry = readdir(dir))
			if (ends_with(entry->d_name, ".bin") && file_size(root + entry->d_name) >= 0) names.push_back(entry->d_name);
		closedir(dir);
	}
	return names;
}

/* First line of a mark: the language; then the images used. */
std::vector<std::string> read_mark(const std::string& path)
{
	std::vector<std::string> lines(1);
	char text[1200];
	const int fd = open(path.c_str(), O_RDONLY | O_BINARY);
	const ssize_t n = fd < 0 ? 0 : read(fd, text, sizeof(text));
	if (fd >= 0) close(fd);
	for (ssize_t i = 0; i < n; i++)
		if (text[i] == '\n') lines.push_back("");
		else lines.back() += text[i];
	return lines;
}

/* All the files are there: the images named in the mark go, then the mark. */
void delete_images(Prepare& p)
{
	const std::vector<std::string> lines = read_mark(p.root + FINISHED);
	bool gone = true;
	for (size_t i = 1; i < lines.size(); i++)
	{
		Disc disc;
		std::string serial;
		disc.name = lines[i];
		if (disc.name.empty() || disc.name.find_first_of("/\\:") != std::string::npos || file_size(p.root + disc.name) < 0) continue;
		/* Still the one that was used? */
		if (identify(p.root, disc, serial) != DISC_OK || lines[0] != s_versions[disc.version].name) continue;
		if (unlink((p.root + disc.name).c_str()) == 0) p.log(("[prepare] deleted " + disc.name).c_str());
		else { gone = false; p.log(format("[prepare] %s couldn't be deleted, error %d", disc.name.c_str(), errno).c_str()); }
	}
	if (gone) unlink((p.root + FINISHED).c_str());
}

const char* const NEEDED = "Copy the .bin images of your own two Driver 2 discs, both of the same version (European in English, French, "
	"German, Italian or Spanish, or American), beside default.xex, and start the game again. Any names will do, such as disc1.bin and disc2.bin.";
const char* const REQUIS = "Copiez les images .bin de vos deux disques de Driver 2, tous deux de la même version (européenne en français, anglais, "
	"allemand, italien ou espagnol, ou américaine), à côté de default.xex, puis relancez le jeu. Leurs noms sont libres, par exemple disc1.bin et disc2.bin.";

}

PrepareResult Prepare_Run(Prepare& p)
{
	const std::string& root = p.root;
	if (file_size(root + FINISHED) >= 0) { delete_images(p); return PREPARE_READY; }
	const bool resumed = file_size(root + WORKING) >= 0;
	if (!resumed && file_size(root + "DRIVER2/LEVELS/CHICAGO.LEV") >= 0) return PREPARE_READY;

	/* The images beside default.xex. */
	std::vector<Disc> discs;
	std::string refused, refuse;
	const std::vector<std::string> names = images_in(root);
	for (size_t i = 0; i < names.size(); i++)
	{
		Disc disc;
		std::string serial;
		disc.name = names[i];
		const char* n = disc.name.c_str();
		const Identity is = identify(root, disc, serial);
		p.log(format("[prepare] %s, %lld bytes: %s", n, file_size(root + disc.name), is == DISC_OK ?
			format("%s disc %d", s_versions[disc.version].name, disc.number).c_str() : is == DISC_NOT_RAW ? "not a raw image" :
			is == DISC_SHORT ? "incomplete" : is == DISC_DAMAGED ? "damaged" : ("another disc " + serial).c_str()).c_str());
		if (is == DISC_OK) { discs.push_back(disc); continue; }
		if (!refused.empty()) refused += "\n", refuse += "\n";
		switch (is)
		{
		case DISC_NOT_RAW:
			refused += format("%s is not a raw disc image with 2352-byte sectors.", n);
			refuse += format("%s n'est pas une image de disque brute, avec des secteurs de 2352 octets.", n);
			break;
		case DISC_SHORT:
			refused += format("%s is incomplete: copy it again.", n);
			refuse += format("%s est incomplet : copiez-le à nouveau.", n);
			break;
		case DISC_DAMAGED:
			refused += format("%s is damaged: copy it again.", n);
			refuse += format("%s est abîmé : copiez-le à nouveau.", n);
			break;
		default:
			refused += format("%s is not a Driver 2 disc that this game can use%s.", n, serial.empty() ? "" : (" (it is " + serial + ")").c_str());
			refuse += format("%s n'est pas un disque de Driver 2 utilisable ici%s.", n, serial.empty() ? "" : (" (c'est " + serial + ")").c_str());
		}
	}
	const Disc* found[VERSIONS][2] = {};
	for (size_t i = 0; i < discs.size(); i++)
	{
		const Disc*& place = found[discs[i].version][discs[i].number - 1];
		if (!place) place = &discs[i];
	}
	int version = -1;	/* the one with both discs */
	for (int v = 0; v < VERSIONS; v++)
	{
		if (!found[v][0] || !found[v][1]) continue;
		if (version >= 0)
			return fail(p, "One version only", "Une seule version",
				format("The %s and the %s discs are both here. Leave the two discs of one version beside default.xex, and start the game again.",
					s_versions[version].name, s_versions[v].name),
				format("Les disques %s et %s sont tous là. Laissez les deux disques d'une seule version à côté de default.xex, puis relancez le jeu.",
					s_versions[version].noms, s_versions[v].noms));
		version = v;
	}
	if (version < 0)
	{
		if (!refused.empty()) refused += "\n", refuse += "\n";
		if (discs.empty())
			return fail(p, names.empty() ? "Driver 2 needs your two discs" : "These files can't be used",
				names.empty() ? "Driver 2 a besoin de vos deux disques" : "Ces fichiers ne conviennent pas", refused + NEEDED, refuse + REQUIS);
		const Disc *other = 0, &one = discs[0];
		for (size_t i = 1; i < discs.size(); i++) if (discs[i].version != one.version) other = &discs[i];
		if (other)
			return fail(p, "Two different versions", "Deux versions différentes",
				refused + format("%s is the %s disc %d, but %s is the %s disc %d. Both discs must be of the same version.", one.name.c_str(),
					s_versions[one.version].name, one.number, other->name.c_str(), s_versions[other->version].name, other->number),
				refuse + format("%s est le disque %d %s, mais %s est le disque %d %s. Les deux disques doivent être de la même version.", one.name.c_str(),
					one.number, s_versions[one.version].nom, other->name.c_str(), other->number, s_versions[other->version].nom));
		const char *name = s_versions[one.version].name, *nom = s_versions[one.version].nom;
		return fail(p, format("Disc %d is missing", 3 - one.number).c_str(), format("Il manque le disque %d", 3 - one.number).c_str(),
			refused + format("%s is the %s disc %d. Copy the .bin of the %s disc %d beside it, and start the game again.", one.name.c_str(),
				name, one.number, name, 3 - one.number),
			refuse + format("%s est le disque %d %s. Copiez à côté le .bin du disque %d %s, puis relancez le jeu.", one.name.c_str(), one.number,
				nom, 3 - one.number, nom));
	}
	const std::string language = s_versions[version].name;
	if (file_size(root + "DRIVER2/LANG/EN_GAME.LTXT") < 0)
		return fail(p, "Files are missing", "Il manque des fichiers",
			"The DRIVER2 folder that comes with default.xex is not beside it, or not whole. Copy it again, and start the game again.",
			"Le dossier DRIVER2 fourni avec default.xex n'est pas à côté de lui, ou pas complet. Copiez-le à nouveau, puis relancez le jeu.");
	if (resumed)
	{
		const std::string before = read_mark(root + WORKING)[0];
		if (!before.empty() && before != language)
		{
			const char* avant = before.c_str();
			for (int v = 0; v < VERSIONS; v++) if (before == s_versions[v].name) avant = s_versions[v].noms;
			return fail(p, "Two different versions", "Deux versions différentes",
				format("The files were begun with the %s discs, and these are the %s ones. Put the %s discs back, or delete the DRIVER2 folder and "
					"copy the one that comes with default.xex again.", before.c_str(), language.c_str(), before.c_str()),
				format("Les fichiers ont été commencés avec les disques %s, et ceux-ci sont %s. Remettez les disques %s, ou supprimez le dossier "
					"DRIVER2 et copiez à nouveau celui fourni avec default.xex.", avant, s_versions[version].noms, avant));
		}
	}

	/* What there is to do; the discs share many files, which are the same. */
	struct Job { const Disc* disc; std::vector<Entry> files; } jobs[2];
	Work w(p);
	unsigned long long room = 0;
	struct statvfs drive;
	const bool known = !PREPARE_NO_CHECK && statvfs(root.c_str(), &drive) == 0 && drive.f_frsize;
	const unsigned long long cluster = known ? drive.f_frsize : 1;
	for (int d = 0; d < 2; d++)
	{
		jobs[d].disc = found[version][d];
		const std::vector<Entry>& files = jobs[d].disc->files;
		for (size_t i = 0; i < files.size(); i++)
		{
			bool twice = false;
			for (size_t k = 0; d && k < jobs[0].files.size() && !twice; k++) twice = jobs[0].files[k].path == files[i].path;
			if (twice) continue;
			jobs[d].files.push_back(files[i]);
			w.total += files[i].sectors();
			const unsigned long long bytes = is_voices(files[i]) ? files[i].sectors() * 8064ull : out_bytes(files[i]);
			if (is_voices(files[i]) || file_size(root + files[i].path) != (long long)bytes) room += (bytes + cluster - 1) / cluster * cluster;
		}
	}
	room += 16 << 20;
	const unsigned long long available = known ? (unsigned long long)drive.f_bavail * drive.f_frsize : 0;
	p.log(format("[prepare] %s, %s: %u sectors, %u MB needed, %u MB free", language.c_str(), resumed ? "going on" : "new", w.total,
		(unsigned)(room >> 20), (unsigned)(available >> 20)).c_str());
	const unsigned lacking = known && available < room ? (unsigned)((room - available) >> 20) + 1 : 0;
	if (lacking)
		return fail(p, "Not enough free space", "Pas assez de place",
			format("%u MB more are needed on this drive. Make some room, and start the game again. Your images are intact.", lacking),
			format("Il manque %u Mo sur ce disque. Faites de la place, puis relancez le jeu. Vos images sont intactes.", lacking));

	p.title = p.french ? "Préparation de Driver 2" : "Preparing Driver 2";
	p.body = p.french ?
		"Les fichiers du jeu sont extraits de vos deux disques. Cela n'arrive qu'une fois et prend quelques minutes : laissez la console allumée. "
		"Si elle s'éteint, relancez le jeu et le travail reprendra. À la fin, les deux images .bin sont supprimées de la console et le jeu démarre." :
		"The game's files are being extracted from your two discs. This happens once and takes a few minutes: keep the console on. "
		"If it goes off, start the game again and the work goes on. At the end both .bin images are deleted from the console and the game starts.";
	p.progress(p, 0, w.total);

	Outcome outcome = WORK_OK;
	const Disc* at = jobs[0].disc;
	{
		Output mark(root + WORKING);
		const std::string text = language + "\n" + jobs[0].disc->name + "\n" + jobs[1].disc->name + "\n";
		w.where = WORKING;
		if (mark.fd < 0) outcome = w.fail(WORK_WRITE, -1, "");
		else if (!write_all(mark.fd, (const unsigned char*)text.data(), text.size()) || !mark.finish()) outcome = w.fail(WORK_WRITE, mark.fd, mark.part);
	}
	if (!s_versions[version].english && outcome == WORK_OK)	/* the voices' subtitles that come with the game are English */
	{
		const std::string folder = root + "DRIVER2/XA/";
		std::vector<std::string> subtitles;
		if (DIR* dir = opendir(folder.c_str()))
		{
			while (dirent* entry = readdir(dir)) if (ends_with(entry->d_name, ".SBN")) subtitles.push_back(entry->d_name);
			closedir(dir);
		}
		for (size_t i = 0; i < subtitles.size(); i++) unlink((folder + subtitles[i]).c_str());
	}
	for (int d = 0; d < 2 && outcome == WORK_OK; d++)
	{
		at = jobs[d].disc;
		Image image(root + at->name);
		for (size_t i = 0; i < jobs[d].files.size() && outcome == WORK_OK; i++)
			outcome = is_voices(jobs[d].files[i]) ? extract_voices(w, image, jobs[d].files[i]) : extract(w, image, jobs[d].files[i]);
	}
	/* Once more before the images go: every file there, and whole. */
	for (int d = 0; d < 2 && outcome == WORK_OK; d++)
		for (size_t i = 0; i < jobs[d].files.size() && outcome == WORK_OK; i++)
		{
			const Entry& e = jobs[d].files[i];
			if (is_voices(e) || file_size(root + e.path) == (long long)out_bytes(e)) continue;
			w.where = e.path;
			outcome = w.fail(WORK_WRITE, -1, "");
		}
	if (outcome == WORK_OK && rename((root + WORKING).c_str(), (root + FINISHED).c_str()) != 0) outcome = w.fail(WORK_WRITE, -1, "");
	if (outcome != WORK_OK) p.log(format("[prepare] stopped at %s, error %d", w.where.c_str(), w.error).c_str());
	if (outcome == WORK_READ)
		return fail(p, "A disc image can't be read", "Une image de disque est illisible",
			format("%s is damaged, or couldn't be read, at %s. Copy it to the console again, and start the game again: the work will go on.",
				at->name.c_str(), w.where.c_str()),
			format("%s est abîmé, ou n'a pas pu être lu, à %s. Copiez-le à nouveau sur la console, puis relancez le jeu : le travail reprendra.",
				at->name.c_str(), w.where.c_str()));
	if (outcome == WORK_WRITE)
		return fail(p, "A file can't be written", "Un fichier n'a pas pu être écrit",
			format("%s couldn't be written (error %d). Check the free space of this drive, and start the game again: the work will go on. "
				"Your images are intact.", w.where.c_str(), w.error),
			format("%s n'a pas pu être écrit (erreur %d). Vérifiez la place libre sur ce disque, puis relancez le jeu : le travail reprendra. "
				"Vos images sont intactes.", w.where.c_str(), w.error));
	p.progress(p, w.total, w.total);
	delete_images(p);
	p.summary = format("%s discs: %u files written, %u MB", language.c_str(), w.written, (unsigned)(w.bytes >> 20));
	return PREPARE_DONE;
}
