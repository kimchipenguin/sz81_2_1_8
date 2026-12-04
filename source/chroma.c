/* chroma.c - see chroma.h */

#include "chroma.h"

/* As cvtChroma() of sz81's SDL front end */
const unsigned long chroma_rgb[16] = {
	0x000000, 0x0000b0, 0xb00000, 0xb000b0, 0x00b000, 0x00b0b0, 0xb0b000, 0xb0b0b0,
	0x000000, 0x0000ff, 0xff0000, 0xff00ff, 0x00ff00, 0x00ffff, 0xffff00, 0xffffff
};

void chroma_scan(const unsigned char *bmp, const unsigned char *col, int n,
		long used[16]) {
	int i;

	for (i = 0; i < n; i++) {
		if (bmp[i]) used[col[i] & 15]++;
		if (bmp[i] != 0xff) used[col[i] >> 4]++;
	}
}

int chroma_mask(const unsigned char *bmp, const unsigned char *col, int n,
		int c, unsigned char *mask) {
	unsigned char any = 0, m;
	int i;

	for (i = 0; i < n; i++) {
		m = (col[i] & 15) == c ? bmp[i] : 0;
		if ((col[i] >> 4) == c) m |= (unsigned char)~bmp[i];
		mask[i] = m;
		any |= m;
	}
	return any != 0;
}
