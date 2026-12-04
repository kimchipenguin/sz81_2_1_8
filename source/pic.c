/* pic.c - see pic.h. The file's numbers are little-endian. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pic.h"

static unsigned long le32(const unsigned char *p) {
	return p[0] | (unsigned long)p[1] << 8 | (unsigned long)p[2] << 16 |
		(unsigned long)p[3] << 24;
}

static unsigned le16(const unsigned char *p) {
	return p[0] | p[1] << 8;
}

void pic_free(PIC *p) {
	free(p->pixels);
	p->pixels = NULL;
}

int pic_load_bmp8(const char *filename, PIC *p) {
	unsigned char head[54], quad[4];
	unsigned long offset, hsize, used;
	long w, h, y, stride;
	unsigned char *line = NULL, *out;
	int i, bpp, topdown = 0, ok = 0;
	FILE *f;

	memset(p, 0, sizeof(*p));
	if ((f = fopen(filename, "rb")) == NULL) return -1;
	if (fread(head, 1, sizeof(head), f) != sizeof(head) ||
		head[0] != 'B' || head[1] != 'M')
		goto done;
	offset = le32(head + 10);
	hsize = le32(head + 14);
	w = (long)le32(head + 18);
	h = (long)le32(head + 22);
	if (h & 0x80000000UL) {		/* rows from the top */
		h = (long)(0x100000000ULL - (unsigned long)h) & 0xffffffffUL;
		topdown = 1;
	}
	used = le32(head + 46);
	bpp = le16(head + 28);
	if (hsize < 40 || (bpp != 8 && bpp != 4) || le32(head + 30) != 0 ||
		w < 1 || h < 1 || w > 4096 || h > 4096)
		goto done;
	p->ncolors = used && used <= (1UL << bpp) ? (int)used : 1 << bpp;
	if (fseek(f, 14 + hsize, SEEK_SET)) goto done;
	for (i = 0; i < p->ncolors; i++) {
		if (fread(quad, 1, 4, f) != 4) goto done;
		p->colors[i].b = quad[0];
		p->colors[i].g = quad[1];
		p->colors[i].r = quad[2];
	}
	stride = ((w * bpp + 31) / 32) * 4;
	p->w = w;
	p->h = h;
	if ((p->pixels = malloc(w * h)) == NULL || (line = malloc(stride)) == NULL ||
		fseek(f, offset, SEEK_SET))
		goto done;
	for (y = 0; y < h; y++) {
		if (fread(line, 1, stride, f) != (size_t)stride) goto done;
		out = p->pixels + (topdown ? y : h - 1 - y) * w;
		if (bpp == 8)
			memcpy(out, line, w);
		else
			for (i = 0; i < w; i++)
				out[i] = i & 1 ? line[i / 2] & 15 : line[i / 2] >> 4;
	}
	ok = 1;
done:
	free(line);
	fclose(f);
	if (!ok) pic_free(p);
	return ok ? 0 : -1;
}
