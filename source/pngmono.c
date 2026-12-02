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

int png_save_mono(const char *filename, const unsigned char *bmp, int width,
	int height, int stride, int scale, unsigned long set, unsigned long clear) {
	static const unsigned char signature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
	unsigned char ihdr[13], plte[6], out[4096], *row;
	long w = (long)width * scale, h = (long)height * scale;
	long bytes = (w + 7) / 8, x, y;
	int ok, flush, s;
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
	ihdr[8] = 1;	/* bits per pixel */
	ihdr[9] = 3;	/* palette */
	ihdr[10] = ihdr[11] = ihdr[12] = 0;
	/* Colour 0 for a clear bit, 1 for a set one */
	plte[0] = clear >> 16; plte[1] = clear >> 8; plte[2] = clear;
	plte[3] = set >> 16; plte[4] = set >> 8; plte[5] = set;
	ok = fwrite(signature, 8, 1, fp) == 1 && chunk(fp, "IHDR", ihdr, 13) &&
		chunk(fp, "PLTE", plte, 6);

	memset(&z, 0, sizeof(z));
	ok = ok && deflateInit2(&z, Z_DEFAULT_COMPRESSION, Z_DEFLATED,
		12, 5, Z_DEFAULT_STRATEGY) == Z_OK;	/* about 32 KB of RAM */
	for (y = 0; ok && y < h; y++) {
		const unsigned char *src = bmp + (y / scale) * (long)stride;

		memset(row, 0, 1 + bytes);	/* row[0]: no filter */
		for (x = 0; x < width; x++) {
			if (!(src[x >> 3] & (0x80 >> (x & 7)))) continue;
			for (s = 0; s < scale; s++) {
				long d = x * scale + s;

				row[1 + (d >> 3)] |= 0x80 >> (d & 7);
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
