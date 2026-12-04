/* pngmono.h - PNGs of the ZX picture */
#ifndef PNGMONO_H
#define PNGMONO_H

/* bmp: height rows of stride bytes, width pixels each, left pixel in the top
 * bit; scaled by scale. Set bits are drawn in the colour set (0xRRGGBB),
 * clear ones in clear. Written as a palette PNG with 1 bit per pixel.
 * On exit: returns 0 on success else -1 */
int png_save_mono(const char *filename, const unsigned char *bmp, int width,
	int height, int stride, int scale, unsigned long set, unsigned long clear);

/* The same with a colour byte in col for each byte of bmp (see chroma.h),
 * written with 4 bits a pixel and the 16 colours of palette */
int png_save_chroma(const char *filename, const unsigned char *bmp,
	const unsigned char *col, int width, int height, int stride, int scale,
	const unsigned long palette[16]);

#endif
