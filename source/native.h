/* native.h - the native front end (no SDL): what native.c, which has the
 * logic, asks of the screen side, native_gem.c (and the Mac test) */
#ifndef NATIVE_H
#define NATIVE_H

/* The window: opened at width x height ZX pixels, zoomed scale times */
int nv_init(void);			/* with the AES; returns FALSE on error */
void nv_desktop(int *w, int *h);
int nv_open_window(int width, int height, int scale);
/* The ZX picture: 1 bit a pixel, stride bytes a row, set bits in ink. Only
 * the rows that changed are drawn */
void nv_picture(const unsigned char *bmp, int width, int height, int stride,
	int scale, unsigned long ink, unsigned long paper);
void nv_title(const char *title);
int nv_focus(void);			/* our window is the top one */
void nv_pump(void);			/* the AES's messages */
void nv_exit(void);

/* atari.c: the GEM side of the keys sz81 uses itself (F1, F2) */
void atari_function_key(int sym);

#endif
