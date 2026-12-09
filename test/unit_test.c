/* unit_test.c - the BMP loader, the PNG writer against its
 * input. Run from the project folder (it reads data/) with a scratch
 * folder as argument. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "pic.h"
#include "pngmono.h"
#include "chroma.h"
#include "emu_sound.h"

static int bad;

int sound_freq;				/* sound.c's */
void front_sound_lock(int on) { (void)on; }
void sdl_sound_frame(unsigned char *data, int len);

/* the sound buffer in and out, and the sample formats */
static void sound(void) {
	static unsigned char in[3000], out[3000];
	unsigned char src[4] = { 0x00, 0x80, 0xff, 0x40 };
	unsigned char b[8];
	unsigned short w[8];
	int i, round, n, got = 0;

	for (round = 0; round < 40; round++) {		/* over the wrap */
		for (i = 0; i < 3000; i++) in[i] = (unsigned char)(round + i * 7);
		sdl_sound_frame(in, 3000);
		n = emu_sound_read(out, 1000);
		n += emu_sound_read(out + n, 5000);
		if (n != 3000 || memcmp(in, out, 3000)) got++;
	}
	if (emu_sound_read(out, 10) != 0) got++;
	emu_sound_convert(src, 4, 1, b, 8, 1, 1, 0);	/* signed mono */
	if (b[0] != 0x80 || b[1] != 0x00 || b[2] != 0x7f || b[3] != 0xc0) got++;
	emu_sound_convert(src, 2, 1, b, 8, 0, 2, 0);	/* mono into stereo */
	if (b[0] != 0x00 || b[1] != 0x00 || b[2] != 0x80 || b[3] != 0x80) got++;
	emu_sound_convert(src, 2, 2, b, 8, 1, 1, 0);	/* stereo into mono */
	if (b[0] != 0xc0 || b[1] != 0x1f) got++;
	emu_sound_convert(src, 2, 1, w, 16, 1, 1, 0);	/* 16 bit */
	if (w[0] != 0x8000 || w[1] != 0x0000) got++;
	emu_sound_convert(src, 2, 1, w, 16, 1, 1, 1);	/* low byte first */
	if (w[0] != 0x0080 || w[1] != 0x0000) got++;
	/* the long word path, every length and a tail */
	for (n = 0; n <= 40; n++) {
		static union { double align; unsigned char c[48]; } s_, d_;

		for (i = 0; i < 48; i++) { s_.c[i] = i * 11; d_.c[i] = 0x55; }
		emu_sound_convert(s_.c, n, 1, d_.c, 8, 1, 1, 0);
		for (i = 0; i < 48; i++)
			if (d_.c[i] != (i < n ? (unsigned char)(s_.c[i] ^ 0x80) : 0x55)) got++;
	}
	if (got) { printf("sound: %d failures\n", got); bad++; }
}

static unsigned long be32(const unsigned char *p) {
	return (unsigned long)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

/* A checksum of what the loader makes of a file (size, palette, pixels);
 * the values are what SDL_LoadBMP gave for the same files */
static void bmp(const char *name, unsigned long want) {
	PIC p;
	unsigned long h = 5381;
	int i;

	if (pic_load_bmp8(name, &p)) {
		printf("%s: cannot load\n", name);
		bad++;
		return;
	}
	h = (h * 33) ^ p.w; h = (h * 33) ^ p.h; h = (h * 33) ^ p.ncolors;
	for (i = 0; i < p.ncolors; i++) {
		h = (h * 33) ^ p.colors[i].r; h = (h * 33) ^ p.colors[i].g; h = (h * 33) ^ p.colors[i].b;
	}
	for (i = 0; i < p.w * p.h; i++) h = (h * 33) ^ p.pixels[i];
	h &= 0xffffffffUL;
	if (getenv("BMP_SUMS")) printf("%s 0x%08lxUL\n", name, h);
	else if (h != want) { printf("%s: checksum %08lx, not %08lx\n", name, h, want); bad++; }
	pic_free(&p);
}

static void png(const char *dir) {
	static unsigned char file[1 << 20], comp[1 << 20], raw[1 << 22];
	int iter;

	srand(1);
	for (iter = 0; iter < 300; iter++) {
		int w = 1 + rand() % 320, h = 1 + rand() % 60, stride = w / 8 + 1 + rand() % 2;
		int scale = 1 + rand() % 3, noisy = rand() & 1, x, y;
		unsigned long set = rand() & 0xffffff, clear = rand() & 0xffffff;
		unsigned char *b = calloc(stride, h);
		unsigned long n, pos = 8, clen = 0, W = 0, H = 0;
		uLongf rawlen = sizeof(raw);
		char name[400];
		int diff = 0;
		FILE *f;

		for (y = 0; y < stride * h; y++) b[y] = noisy ? rand() : (y % 7 ? 0 : 0xf0);
		snprintf(name, sizeof(name), "%s/unit.png", dir);
		if (png_save_mono(name, b, w, h, stride, scale, set, clear) || !(f = fopen(name, "rb"))) {
			bad++;
			break;
		}
		n = fread(file, 1, sizeof(file), f);
		fclose(f);
		while (pos + 12 <= n) {
			unsigned long len = be32(file + pos);
			unsigned char *d = file + pos + 8;

			if (!memcmp(file + pos + 4, "IHDR", 4)) { W = be32(d); H = be32(d + 4); }
			if (!memcmp(file + pos + 4, "PLTE", 4) &&
				(be32(d) >> 8 != clear || (be32(d + 2) & 0xffffff) != set)) diff++;
			if (!memcmp(file + pos + 4, "IDAT", 4)) { memcpy(comp + clen, d, len); clen += len; }
			if (be32(d + len) != crc32(0, file + pos + 4, len + 4)) diff++;
			pos += len + 12;
		}
		if (W != (unsigned long)w * scale || H != (unsigned long)h * scale ||
			uncompress(raw, &rawlen, comp, clen) != Z_OK || rawlen != H * (1 + (W + 7) / 8))
			diff++;
		else
			for (y = 0; y < (int)H; y++)
				for (x = 0; x < (int)W; x++) {
					int got = (raw[y * (1 + (W + 7) / 8) + 1 + x / 8] >> (7 - x % 8)) & 1;
					int want = (b[y / scale * stride + x / scale / 8] >> (7 - x / scale % 8)) & 1;

					if (got != want) diff++;
				}
		if (diff && bad++ < 3) printf("png %dx%d scale %d: %d differences\n", w, h, scale, diff);
		free(b);
	}
}

/* Chroma's pictures one colour at a time (as native_gem.c draws them)
 * against the pixel's colour taken directly */
static void chroma(void) {
	unsigned char bmp[40], col[40], mask[40], got[320];
	int iter, c, x, i, diff = 0;

	srand(2);
	for (iter = 0; iter < 2000 && !diff; iter++) {
		long used[16] = { 0 };

		for (i = 0; i < 40; i++) {
			bmp[i] = rand() % 3 ? rand() : (rand() & 1) * 0xff;
			col[i] = iter & 1 ? rand() : (rand() & 1) * 0x25 + 0x42;
		}
		chroma_scan(bmp, col, 40, used);
		memset(got, 255, sizeof(got));
		for (c = 0; c < 16; c++) {
			if (chroma_mask(bmp, col, 40, c, mask) != (used[c] != 0)) diff++;
			for (x = 0; x < 320; x++)
				if (mask[x / 8] & (0x80 >> x % 8)) {
					if (got[x] != 255) diff++;
					got[x] = c;
				}
		}
		for (x = 0; x < 320; x++)
			if (got[x] != (bmp[x / 8] & (0x80 >> x % 8) ? col[x / 8] & 15 : col[x / 8] >> 4))
				diff++;
	}
	if (diff) { printf("chroma masks: %d differences\n", diff); bad++; }
}

int main(int argc, char *argv[]) {
	chroma();
	bmp("data/sz81.bmp", 0x09bf43d6UL);		/* 4 bit */
	bmp("data/kbzx80.bmp", 0x3c8dd14bUL);
	bmp("data/kbzx81.bmp", 0x2636c1fdUL);
	bmp("data/zx81.bmp", 0x5432a64fUL);
	png(argc > 1 ? argv[1] : ".");
	sound();
	printf("unit tests: %d bad\n", bad);
	return bad != 0;
}
