/* pngmono.c - see pngmono.h */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "pngmono.h"

static void be32(unsigned char *p, unsigned long v) {
	p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v;
}

static int chunk(FILE *fp, const char *type, const unsigned char *data, unsigned long len) {
	unsigned char head[8], crc[4];
	unsigned long sum;

	be32(head, len);
	memcpy(head + 4, type, 4);
	sum = crc32(0L, head + 4, 4);
	if (len) sum = crc32(sum, data, len);
	be32(crc, sum);
	return fwrite(head, 8, 1, fp) == 1 && (!len || fwrite(data, len, 1, fp) == 1) &&
		fwrite(crc, 4, 1, fp) == 1;
}

/* A palette PNG. depth: bits a pixel (1 or 4), ncolors entries of
 * palette (0xRRGGBB). pixel(): the colour number at x, y of the unscaled
 * picture of width x height */
static int save(const char *filename, int width, int height, int scale, int depth,
		const unsigned long *palette, int ncolors,
		int (*pixel)(const void *pic, int x, int y), const void *pic) {
	static const unsigned char signature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
	unsigned char ihdr[13], plte[3 * 16], out[4096], *row;
	long w = (long)width * scale, h = (long)height * scale;
	long bytes = (w * depth + 7) / 8, x, y;
	int ok, flush, s, i;
	z_stream z;
	FILE *fp;

	if (width < 1 || height < 1 || scale < 1 || (row = malloc(1 + bytes)) == NULL)
		return -1;
	if ((fp = fopen(filename, "wb")) == NULL) {
		free(row);
		return -1;
	}
	be32(ihdr, w);
	be32(ihdr + 4, h);
	ihdr[8] = depth;	/* bits per pixel */
	ihdr[9] = 3;		/* palette */
	ihdr[10] = ihdr[11] = ihdr[12] = 0;
	for (i = 0; i < ncolors; i++) {
		plte[3 * i] = palette[i] >> 16;
		plte[3 * i + 1] = palette[i] >> 8;
		plte[3 * i + 2] = palette[i];
	}
	ok = fwrite(signature, 8, 1, fp) == 1 && chunk(fp, "IHDR", ihdr, 13) &&
		chunk(fp, "PLTE", plte, 3 * ncolors);

	memset(&z, 0, sizeof(z));
	ok = ok && deflateInit2(&z, Z_DEFAULT_COMPRESSION, Z_DEFLATED,
		12, 5, Z_DEFAULT_STRATEGY) == Z_OK;	/* about 32 KB of RAM */
	for (y = 0; ok && y < h; y++) {
		memset(row, 0, 1 + bytes);	/* row[0]: no filter */
		for (x = 0; x < width; x++) {
			int c = pixel(pic, x, y / scale);

			if (!c) continue;
			for (s = 0; s < scale; s++) {
				long d = (x * scale + s) * depth;

				row[1 + (d >> 3)] |= c << (8 - depth - (d & 7));
			}
		}
		z.next_in = row;
		z.avail_in = 1 + bytes;
		flush = y == h - 1 ? Z_FINISH : Z_NO_FLUSH;
		do {
			z.next_out = out;
			z.avail_out = sizeof(out);
			if (deflate(&z, flush) == Z_STREAM_ERROR) ok = 0;
			if (sizeof(out) - z.avail_out)
				ok = ok && chunk(fp, "IDAT", out, sizeof(out) - z.avail_out);
		} while (ok && (z.avail_in || (flush == Z_FINISH && z.avail_out == 0)));
	}
	deflateEnd(&z);
	ok = ok && chunk(fp, "IEND", NULL, 0);
	ok = (fclose(fp) == 0) && ok;
	free(row);
	if (!ok) remove(filename);
	return ok ? 0 : -1;
}

struct bitmap {
	const unsigned char *bmp, *col;
	int stride;
};

static int mono_pixel(const void *pic, int x, int y) {
	const struct bitmap *b = pic;

	return (b->bmp[y * (long)b->stride + (x >> 3)] & (0x80 >> (x & 7))) != 0;
}

static int chroma_pixel(const void *pic, int x, int y) {
	const struct bitmap *b = pic;
	unsigned char c = b->col[y * (long)b->stride + (x >> 3)];

	return mono_pixel(pic, x, y) ? c & 15 : c >> 4;
}

int png_save_mono(const char *filename, const unsigned char *bmp, int width,
	int height, int stride, int scale, unsigned long set, unsigned long clear) {
	struct bitmap b = { bmp, NULL, stride };
	unsigned long palette[2];

	/* Colour 0 for a clear bit, 1 for a set one */
	palette[0] = clear;
	palette[1] = set;
	return save(filename, width, height, scale, 1, palette, 2, mono_pixel, &b);
}

int png_save_chroma(const char *filename, const unsigned char *bmp,
	const unsigned char *col, int width, int height, int stride, int scale,
	const unsigned long palette[16]) {
	struct bitmap b = { bmp, col, stride };

	return save(filename, width, height, scale, 4, palette, 16, chroma_pixel, &b);
}
