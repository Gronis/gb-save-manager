#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

// GBA cartridge header layout: https://problemkaputt.de/gbatek.htm#gbacartridgeheader
#define HEADER_SIZE             0xC0
#define TITLE_ADDR              0xA0
#define TITLE_SIZE              12
#define GAME_CODE_ADDR          0xAC
#define GAME_CODE_SIZE          4
#define MAKER_CODE_ADDR         0xB0
#define MAKER_CODE_SIZE         2
#define FIXED_VALUE_ADDR        0xB2
#define FIXED_VALUE             0x96
#define CHECKSUM_START_ADDR     0xA0
#define CHECKSUM_END_ADDR       0xBC    // inclusive
#define COMPLEMENT_ADDR         0xBD

static void usage(void) {
	fputs(
		"Set GBA header fields and compute the header complement check\n"
		"Usage:\n"
		"        gbaheader [-t <title>] [-c <game code>] [-m <maker code>] <file>\n\n"
		""
		"-t <title>       - game title, up to 12 characters\n"
		"-c <game code>   - game code, up to 4 characters\n"
		"-m <maker code>  - maker code, up to 2 characters\n"
		"<file>           - GBA image to modify in place\n\n"
		""
		"Fields that are not given are left unchanged. Shorter values are\n"
		"padded with zeros. The complement check is always recomputed.\n"
		"\n",
		stderr);
}

static int set_field(unsigned char *header, size_t addr, size_t size,
                     const char *value, const char *name) {
	size_t length = strlen(value);
	if (length > size) {
		fprintf(stderr, "%s '%s' is longer than %zu characters\n", name, value, size);
		return 0;
	}
	memset(header + addr, 0, size);
	memcpy(header + addr, value, length);
	return 1;
}

int main(int argc, char **argv) {
	const char *title = NULL;
	const char *game_code = NULL;
	const char *maker_code = NULL;
	const char *path = NULL;

	for (int i = 1; i < argc; ++i) {
		if (i + 1 < argc && !strcmp(argv[i], "-t")) {
			title = argv[++i];
		} else if (i + 1 < argc && !strcmp(argv[i], "-c")) {
			game_code = argv[++i];
		} else if (i + 1 < argc && !strcmp(argv[i], "-m")) {
			maker_code = argv[++i];
		} else if (path == NULL && argv[i][0] != '-') {
			path = argv[i];
		} else {
			usage();
			return 1;
		}
	}
	if (path == NULL) {
		usage();
		return 1;
	}

	FILE *f = fopen(path, "r+b");
	if (f == NULL) {
		fprintf(stderr, "Unable to open file '%s'\n", path);
		return errno;
	}

	unsigned char header[HEADER_SIZE];
	if (fread(header, 1, HEADER_SIZE, f) != HEADER_SIZE) {
		fprintf(stderr, "File '%s' is smaller than a GBA header\n", path);
		fclose(f);
		return 1;
	}

	// Sanity check that this is a GBA image with our header layout
	if (header[FIXED_VALUE_ADDR] != FIXED_VALUE) {
		fprintf(stderr, "File '%s' has no GBA header (0x%02X is not 0x%02X)\n",
		        path, FIXED_VALUE_ADDR, FIXED_VALUE);
		fclose(f);
		return 1;
	}

	if ((title      && !set_field(header, TITLE_ADDR,      TITLE_SIZE,      title,      "Title"))     ||
	    (game_code  && !set_field(header, GAME_CODE_ADDR,  GAME_CODE_SIZE,  game_code,  "Game code")) ||
	    (maker_code && !set_field(header, MAKER_CODE_ADDR, MAKER_CODE_SIZE, maker_code, "Maker code"))) {
		fclose(f);
		return 1;
	}

	unsigned char checksum = 0;
	for (size_t i = CHECKSUM_START_ADDR; i <= CHECKSUM_END_ADDR; ++i) {
		checksum -= header[i];
	}
	header[COMPLEMENT_ADDR] = checksum - 0x19;

	if (fseek(f, 0, SEEK_SET) != 0 || fwrite(header, 1, HEADER_SIZE, f) != HEADER_SIZE) {
		fprintf(stderr, "Unable to write header to '%s'\n", path);
		fclose(f);
		return 1;
	}
	fclose(f);
	return 0;
}
