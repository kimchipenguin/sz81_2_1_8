/* native_gem.c - the native front end's window: the ZX picture drawn with
 * vrt_cpyfm (any screen depth, the changed rows only), the AES's messages,
 * and the few SDL functions atari.c and the shared code still name. Not
 * built for the Mac test. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <gem.h>
#include <mint/osbind.h>
#include "sdl_engine.h"
#include "emu.h"
#include "atari.h"
#include "native.h"

static short vh, handle = -1, planes;
static short win = -1;
static char title[160] = " sz81 ";

/* the zoomed picture, 1 bit a pixel, and the rows it was made from */
static unsigned short *zoomed;
static unsigned char *shown;
static int pic_w, pic_h, pic_scale, pic_stride, zoom_words, shown_valid;
static unsigned long pic_ink, pic_paper;
static short pens[2];

static unsigned short wide2[256];
static unsigned long wide3[256];

/* atari.c's hooks (it declares them weak, for SDL's driver) */
static int (*message_hook)(const short *message);
static void (*button_hook)(short x, short y, short state, short kstate, short clicks);

void SDL_AtariGem_SetMessageHook(int (*hook)(const short *message)) {
	message_hook = hook;
}

void SDL_AtariGem_SetButtonHook(void (*hook)(short x, short y, short state,
		short kstate, short clicks)) {
	button_hook = hook;
}

char *SDL_VideoDriverName(char *name, int len) {
	snprintf(name, len, "gem");
	return name;
}

static long hz200(void) { return *(volatile long *)0x4ba; }

Uint32 SDL_GetTicks(void) {
	return (Uint32)Supexec(hz200) * 5;
}

void SDL_Delay(Uint32 ms) {
	Uint32 t = SDL_GetTicks();

	while (SDL_GetTicks() - t < ms)
		;
}

static void tables(void) {
	int b, i;

	for (b = 0; b < 256; b++) {
		unsigned long two = 0, three = 0;

		for (i = 7; i >= 0; i--) {
			two = two << 2 | ((b >> i) & 1) * 3;
			three = three << 3 | ((b >> i) & 1) * 7;
		}
		wide2[b] = two;
		wide3[b] = three;
	}
}

int nv_init(void) {
	short work_in[11], work_out[57], ext[57], d;
	int i;

	if (appl_init() < 0) return FALSE;	/* wrapped: see atari.c */
	vh = handle = graf_handle(&d, &d, &d, &d);
	for (i = 0; i < 10; i++) work_in[i] = 1;
	work_in[10] = 2;
	v_opnvwk(work_in, &vh, work_out);
	if (!vh) return FALSE;
	vq_extnd(vh, 1, ext);
	planes = ext[4];
	graf_mouse(ARROW, NULL);
	tables();
	return TRUE;
}

void nv_desktop(int *w, int *h) {
	GRECT d;

	wind_get_grect(0, WF_WORKXYWH, &d);
	*w = d.g_w;
	*h = d.g_h + d.g_y;
}

/* A window whose work area starts on a word boundary: some VDIs (TT) are
 * much slower elsewhere */
static short snapped_x(short x) {
	GRECT b, w;

	b.g_x = x; b.g_y = 100; b.g_w = 200; b.g_h = 100;
	wind_calc_grect(WC_WORK, NAME | CLOSER | MOVER, &b, &w);
	return x - (w.g_x & 15) + ((w.g_x & 15) >= 8 ? 16 : 0);
}

int nv_open_window(int width, int height, int scale) {
	GRECT d, w, b;

	wind_get_grect(0, WF_WORKXYWH, &d);
	w.g_w = width * scale;
	w.g_h = height * scale;
	w.g_x = d.g_x + (d.g_w > w.g_w ? (d.g_w - w.g_w) / 2 : 0);
	w.g_y = d.g_y + (d.g_h > w.g_h ? (d.g_h - w.g_h) / 2 : 0);
	wind_calc_grect(WC_BORDER, NAME | CLOSER | MOVER, &w, &b);
	b.g_x = snapped_x(b.g_x < d.g_x ? d.g_x : b.g_x);
	if (b.g_y < d.g_y) b.g_y = d.g_y;
	if (win >= 0) {
		wind_set_grect(win, WF_CURRXYWH, &b);
	} else {
		win = wind_create_grect(NAME | CLOSER | MOVER, &d);
		if (win < 0) return FALSE;
		wind_set_str(win, WF_NAME, title);
		wind_open_grect(win, &b);
	}
	shown_valid = 0;
	return TRUE;
}

/* ------------------------------------------------------------ the picture */

/* The VDI pen nearest to a colour 0xRRGGBB */
static short nearest(unsigned long rgb) {
	short pen, best = G_BLACK, c[3], n = planes >= 4 ? 16 : 1 << planes;
	long bestd = 0x7fffffffL, d;
	int r = (rgb >> 16 & 0xff) * 1000L / 255, g = (rgb >> 8 & 0xff) * 1000L / 255,
		bl = (rgb & 0xff) * 1000L / 255;

	for (pen = 0; pen < n; pen++) {
		if (!vq_color(vh, pen, 1, c)) continue;
		d = (long)(c[0] - r) * (c[0] - r) + (long)(c[1] - g) * (c[1] - g) +
			(long)(c[2] - bl) * (c[2] - bl);
		if (d < bestd) {
			bestd = d;
			best = pen;
		}
	}
	return best;
}

/* The pens for ink and paper: in true colour two of our own with exactly
 * these colours, else the nearest the screen has */
static void set_colours(unsigned long ink, unsigned long paper) {
	unsigned long rgb[2];
	int i;

	pic_ink = ink;
	pic_paper = paper;
	rgb[0] = ink;
	rgb[1] = paper;
	for (i = 0; i < 2; i++) {
		if (planes > 8) {
			short c[3];

			c[0] = (rgb[i] >> 16 & 0xff) * 1000L / 255;
			c[1] = (rgb[i] >> 8 & 0xff) * 1000L / 255;
			c[2] = (rgb[i] & 0xff) * 1000L / 255;
			pens[i] = 250 + i;
			vs_color(vh, pens[i], c);
		} else {
			pens[i] = nearest(rgb[i]);
		}
	}
	if (pens[0] == pens[1]) {		/* never invisible */
		pens[0] = ink < paper ? G_BLACK : G_WHITE;
		pens[1] = ink < paper ? G_WHITE : G_BLACK;
	}
}

static void zoom_row(const unsigned char *s, int y) {
	long stride = zoom_words * 2L;
	unsigned char *d = (unsigned char *)zoomed + (long)y * pic_scale * stride;
	int x, n = pic_w / 8, r;

	if (pic_scale == 2) {
		unsigned short *o = (unsigned short *)d;

		for (x = 0; x < n; x++) *o++ = wide2[s[x]];
	} else if (pic_scale >= 3) {
		unsigned char *o = d;

		for (x = 0; x < n; x++) {
			unsigned long v = wide3[s[x]];

			*o++ = v >> 16; *o++ = v >> 8; *o++ = v;
		}
	} else {
		memcpy(d, s, n);
	}
	for (r = 1; r < pic_scale; r++) memcpy(d + r * stride, d, stride);
}

static int clip(GRECT *r, const GRECT *c) {
	short x = r->g_x > c->g_x ? r->g_x : c->g_x;
	short y = r->g_y > c->g_y ? r->g_y : c->g_y;
	short x1 = r->g_x + r->g_w < c->g_x + c->g_w ? r->g_x + r->g_w : c->g_x + c->g_w;
	short y1 = r->g_y + r->g_h < c->g_y + c->g_h ? r->g_y + r->g_h : c->g_y + c->g_h;

	r->g_x = x; r->g_y = y; r->g_w = x1 - x; r->g_h = y1 - y;
	return r->g_w > 0 && r->g_h > 0;
}

/* Draws what of dirty (screen pixels) shows of the window */
static void paint(const GRECT *dirty) {
	GRECT work, desk, r, pic;
	MFDB src, screen;
	short pxy[8];

	if (win < 0 || !zoomed) return;
	memset(&screen, 0, sizeof(screen));
	memset(&src, 0, sizeof(src));
	src.fd_addr = zoomed;
	src.fd_w = pic_w * pic_scale;
	src.fd_h = pic_h * pic_scale;
	src.fd_wdwidth = zoom_words;
	src.fd_nplanes = 1;
	wind_update(BEG_UPDATE);
	graf_mouse(M_OFF, NULL);
	wind_get_grect(0, WF_WORKXYWH, &desk);
	wind_get_grect(win, WF_WORKXYWH, &work);
	wind_get_grect(win, WF_FIRSTXYWH, &r);
	while (r.g_w > 0 && r.g_h > 0) {
		pic.g_x = work.g_x; pic.g_y = work.g_y;
		pic.g_w = src.fd_w; pic.g_h = src.fd_h;
		if (clip(&r, dirty) && clip(&r, &desk) && clip(&pic, &r)) {
			pxy[0] = pic.g_x - work.g_x; pxy[1] = pic.g_y - work.g_y;
			pxy[2] = pxy[0] + pic.g_w - 1; pxy[3] = pxy[1] + pic.g_h - 1;
			pxy[4] = pic.g_x; pxy[5] = pic.g_y;
			pxy[6] = pic.g_x + pic.g_w - 1; pxy[7] = pic.g_y + pic.g_h - 1;
			vrt_cpyfm(vh, MD_REPLACE, pxy, &src, &screen, pens);
		}
		wind_get_grect(win, WF_NEXTXYWH, &r);
	}
	graf_mouse(M_ON, NULL);
	wind_update(END_UPDATE);
}

static void paint_rows(int y0, int y1) {
	GRECT work, r;

	wind_get_grect(win, WF_WORKXYWH, &work);
	r.g_x = work.g_x;
	r.g_w = pic_w * pic_scale;
	r.g_y = work.g_y + y0 * pic_scale;
	r.g_h = (y1 - y0) * pic_scale;
	paint(&r);
}

void nv_picture(const unsigned char *bmp, int width, int height, int stride,
		int scale, unsigned long ink, unsigned long paper) {
	int y, first = -1, last = 0, all;

	if (scale > 3) scale = 3;
	if (width != pic_w || height != pic_h || scale != pic_scale || stride != pic_stride) {
		pic_w = width; pic_h = height; pic_scale = scale; pic_stride = stride;
		zoom_words = (width * scale + 15) / 16;
		free(zoomed);
		free(shown);
		zoomed = calloc((long)zoom_words * 2, (long)height * scale);
		shown = malloc((long)stride * height);
		if (!zoomed || !shown) {
			free(zoomed);
			zoomed = NULL;
			pic_w = 0;
			return;
		}
		shown_valid = 0;
	}
	all = !shown_valid;
	if (all || ink != pic_ink || paper != pic_paper) {
		set_colours(ink, paper);
		all = 1;
	}
	/* Zoom the rows that changed, and draw them in bands: rows close
	 * together go in one */
	for (y = 0; y < height; y++) {
		const unsigned char *s = bmp + (long)y * stride;
		int changed = all || memcmp(shown + (long)y * stride, s, width / 8);

		if (changed) {
			memcpy(shown + (long)y * stride, s, width / 8);
			zoom_row(s, y);
			if (first >= 0 && y - last > 8) {
				paint_rows(first, last);
				first = -1;
			}
			if (first < 0) first = y;
			last = y + 1;
		}
	}
	if (first >= 0) paint_rows(first, last);
	shown_valid = 1;
}

/* ------------------------------------------------------------ the AES */

void nv_title(const char *t) {
	snprintf(title, sizeof(title), "%s", t);
	if (win >= 0) wind_set_str(win, WF_NAME, title);
}

int nv_focus(void) {
	short top, d;

	wind_get(0, WF_TOP, &top, &d, &d, &d);
	return win >= 0 && top == win;
}

static void window_message(const short *msg) {
	GRECT r;

	if (msg[0] == AP_TERM) {
		emulator_exit();
		return;
	}
	if (msg[3] != win) return;
	r.g_x = msg[4]; r.g_y = msg[5]; r.g_w = msg[6]; r.g_h = msg[7];
	switch (msg[0]) {
		case WM_REDRAW:
			paint(&r);
			break;
		case WM_TOPPED:
			wind_set(win, WF_TOP, 0, 0, 0, 0);
			break;
		case WM_MOVED:
			r.g_x = snapped_x(r.g_x);
			wind_set_grect(win, WF_CURRXYWH, &r);
			break;
		case WM_CLOSED:
			emulator_exit();
			break;
	}
}

/* All that the AES has waiting. The keys come from the IKBD hook, so those
 * the AES reports are only taken away; a button press goes to atari.c */
void nv_pump(void) {
	short msg[8], mx, my, mb, ks, key, br, got, flags;
	int n;

	for (n = 0; n < 32; n++) {
		flags = MU_MESAG | MU_KEYBD | MU_TIMER;
		graf_mkstate(&mx, &my, &mb, &ks);
		if (n == 0 && !(mb & 1)) flags |= MU_BUTTON;
		got = evnt_multi(flags, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, msg, 0,
			&mx, &my, &mb, &ks, &key, &br);
		if ((got & MU_BUTTON) && button_hook) button_hook(mx, my, mb, ks, br);
		if ((got & MU_MESAG) && !(message_hook && message_hook(msg)))
			window_message(msg);
		if (!(got & (MU_MESAG | MU_KEYBD))) break;
	}
}

void nv_exit(void) {
	if (handle < 0) return;
	if (win >= 0) {
		wind_close(win);
		wind_delete(win);
		win = -1;
	}
	v_clsvwk(vh);
	appl_exit();
	handle = -1;
}
