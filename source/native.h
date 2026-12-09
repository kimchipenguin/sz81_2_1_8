/* native.h - the native front end (no SDL): what native.c, which has the
 * logic, asks of the screen side, native_gem.c (and the Mac test) */
#ifndef NATIVE_H
#define NATIVE_H

/* The window: opened at width x height ZX pixels, zoomed scale times */
int nv_init(void);			/* with the AES; returns FALSE on error */
void nv_desktop(int *w, int *h);
int nv_open_window(int width, int height, int scale);
/* The ZX picture: 1 bit a pixel, stride bytes a row, set bits in ink. With
 * Chroma colours chroma has a colour byte for each byte of bmp (chroma.h)
 * and ink and paper are for screens with too few colours; else it is NULL.
 * Only the rows that changed are drawn */
void nv_picture(const unsigned char *bmp, const unsigned char *chroma,
	int width, int height, int stride, int scale, unsigned long ink,
	unsigned long paper);
void nv_title(const char *title);
int nv_focus(void);			/* our window is the top one */
void nv_pump(void);			/* the AES's messages */
/* atari.c's: every message first (TRUE: taken), and the left button presses
 * evnt_multi reports */
void nv_set_message_hook(int (*hook)(const short *message));
void nv_set_button_hook(void (*hook)(short x, short y, short state,
	short kstate, short clicks));
void nv_alert(const char *text);	/* a GEM alert, one button */
void nv_exit(void);

/* atari.c: the GEM side of the keys sz81 uses itself (F1, F2) */
void atari_function_key(int sym);

#endif
