/* pic.h - loading the 8 bit BMP pictures of data/, without SDL */
#ifndef PIC_H
#define PIC_H

typedef struct {
	unsigned char r, g, b;
} PICRGB;

typedef struct {
	int w, h, ncolors;
	PICRGB colors[256];
	unsigned char *pixels;		/* w * h colour numbers, top row first */
} PIC;

/* An uncompressed 8 bit Windows BMP. On exit: returns 0 on success else -1 */
int pic_load_bmp8(const char *filename, PIC *p);
void pic_free(PIC *p);

#endif
