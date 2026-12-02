/* pngmono.h - a PNG of a 1 bit picture in two colours */
#ifndef PNGMONO_H
#define PNGMONO_H

/* bmp: height rows of stride bytes, width pixels each, left pixel in the top
 * bit; scaled by scale. Set bits are drawn in the colour set (0xRRGGBB),
 * clear ones in clear. Written as a palette PNG with 1 bit per pixel.
 * On exit: returns 0 on success else -1 */
int png_save_mono(const char *filename, const unsigned char *bmp, int width,
	int height, int stride, int scale, unsigned long set, unsigned long clear);

#endif
