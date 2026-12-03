/* gemproto.c - SDL removal, phase D: the ZX81 picture in a GEM window,
 * drawn with the VDI, and what that costs. Not part of sz81.
 *
 * It measures first (results in the window and in GEMPROTO.TXT), then
 * scrolls the picture until you quit:
 *   1 2 3   zoom              b       measure again
 *   n f g h pretend each frame takes 0, 20, 100 or 700 ms to emulate
 *   q, Control+Q or the closer: quit
 * The two click counters show how many clicks into the window the AES
 * reported (a click in evnt_multi) and how many polling saw: click, and
 * compare with the number of clicks made.
 * A file BENCHQ in the folder: quit after measuring (for Hatari). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <gem.h>
#include <mint/osbind.h>
#include "fastvideo.h"
#include "zxscreen.h"

#define W 320
#define H 240
#define BPR 40			/* bytes a row of the 1 bit picture */
#define TEXTLINES 12

static short vh, planes, charw, charh;
static short win = -1, zoom = 2;
static unsigned char picture[H * BPR];
static unsigned short *scaled;		/* the zoomed 1 bit picture */
static int scaled_words;		/* its words a row */
static unsigned char *chunky;		/* 16 bit modes: the direct way */
static MFDB screen_mfdb;
static char text[TEXTLINES][64];
static unsigned short wide2[256];
static unsigned long wide3[256];
static long aes_clicks, polled_clicks, frames;
static int busy_ms;
static FILE *report;

static long hz200(void) { return *(volatile long *)0x4ba; }
static long ticks(void) { return Supexec(hz200); }

/* ------------------------------------------------------------ the picture */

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

static void set_zoom(int z) {
	zoom = z;
	scaled_words = (W * z + 15) / 16;
	free(scaled);
	scaled = calloc((long)scaled_words * 2, (long)H * z);
	free(chunky);
	chunky = planes == 16 ? malloc((long)W * z * H * z * 2) : NULL;
	fv_invalidate();
	if (!scaled || (planes == 16 && !chunky)) {
		form_alert(1, "[3][Out of memory.][ OK ]");
		exit(1);
	}
}

/* source rows y0 up to y1 into the zoomed 1 bit picture */
static void scale_rows(int y0, int y1) {
	long stride = scaled_words * 2L;
	int y, x, r;

	for (y = y0; y < y1; y++) {
		const unsigned char *s = picture + y * BPR;
		unsigned char *d = (unsigned char *)scaled + (long)y * zoom * stride;

		if (zoom == 1) {
			memcpy(d, s, BPR);
		} else if (zoom == 2) {
			unsigned short *o = (unsigned short *)d;

			for (x = 0; x < BPR; x++) *o++ = wide2[s[x]];
		} else {
			unsigned char *o = d;

			for (x = 0; x < BPR; x++) {
				unsigned long v = wide3[s[x]];

				*o++ = v >> 16; *o++ = v >> 8; *o++ = v;
			}
		}
		for (r = 1; r < zoom; r++) memcpy(d + r * stride, d, stride);
	}
}

static void work_area(GRECT *r) {
	wind_get_grect(win, WF_WORKXYWH, r);
}

static int clip(GRECT *r, const GRECT *c) {
	short x = r->g_x > c->g_x ? r->g_x : c->g_x;
	short y = r->g_y > c->g_y ? r->g_y : c->g_y;
	short x1 = r->g_x + r->g_w < c->g_x + c->g_w ? r->g_x + r->g_w : c->g_x + c->g_w;
	short y1 = r->g_y + r->g_h < c->g_y + c->g_h ? r->g_y + r->g_h : c->g_y + c->g_h;

	r->g_x = x; r->g_y = y; r->g_w = x1 - x; r->g_h = y1 - y;
	return r->g_w > 0 && r->g_h > 0;
}

/* The VDI way: the 1 bit picture, any screen depth. r: screen pixels,
 * ox/oy where the picture's corner is */
static void blit_vrt(const GRECT *r, short ox, short oy) {
	static short colour[2] = { G_BLACK, G_WHITE };
	MFDB src;
	short pxy[8];

	memset(&src, 0, sizeof(src));
	src.fd_addr = scaled;
	src.fd_w = W * zoom;
	src.fd_h = H * zoom;
	src.fd_wdwidth = scaled_words;
	src.fd_nplanes = 1;
	pxy[0] = r->g_x - ox; pxy[1] = r->g_y - oy;
	pxy[2] = pxy[0] + r->g_w - 1; pxy[3] = pxy[1] + r->g_h - 1;
	pxy[4] = r->g_x; pxy[5] = r->g_y;
	pxy[6] = r->g_x + r->g_w - 1; pxy[7] = r->g_y + r->g_h - 1;
	vrt_cpyfm(vh, MD_REPLACE, pxy, &src, &screen_mfdb, colour);
}

/* The other way, 16 bit screens: fastvideo.c draws into memory in the
 * screen's format, the VDI copies that */
static void blit_chunky(const GRECT *r, short ox, short oy) {
	MFDB src;
	short pxy[8];

	memset(&src, 0, sizeof(src));
	src.fd_addr = chunky;
	src.fd_w = W * zoom;
	src.fd_h = H * zoom;
	src.fd_wdwidth = (W * zoom + 15) / 16;
	src.fd_nplanes = 16;
	pxy[0] = r->g_x - ox; pxy[1] = r->g_y - oy;
	pxy[2] = pxy[0] + r->g_w - 1; pxy[3] = pxy[1] + r->g_h - 1;
	pxy[4] = r->g_x; pxy[5] = r->g_y;
	pxy[6] = r->g_x + r->g_w - 1; pxy[7] = r->g_y + r->g_h - 1;
	vro_cpyfm(vh, S_ONLY, pxy, &src, &screen_mfdb);
}

static void draw_text(const GRECT *area) {
	GRECT w;
	short pxy[4], d;
	int i;

	work_area(&w);
	pxy[0] = area->g_x; pxy[1] = area->g_y;
	pxy[2] = area->g_x + area->g_w - 1; pxy[3] = area->g_y + area->g_h - 1;
	vs_clip(vh, 1, pxy);
	vsf_color(vh, G_WHITE);
	vsf_interior(vh, FIS_SOLID);
	vsf_perimeter(vh, 0);
	if (w.g_y + H * zoom <= pxy[3]) {
		short bar[4];

		bar[0] = pxy[0]; bar[2] = pxy[2];
		bar[1] = w.g_y + H * zoom > pxy[1] ? w.g_y + H * zoom : pxy[1];
		bar[3] = pxy[3];
		v_bar(vh, bar);
	}
	vst_alignment(vh, TA_LEFT, TA_TOP, &d, &d);
	for (i = 0; i < TEXTLINES; i++)
		v_gtext(vh, w.g_x + 4, w.g_y + H * zoom + 2 + i * charh, text[i]);
	vs_clip(vh, 0, pxy);
}

/* The window's visible rectangles: the picture rows y0 up to y1, and/or
 * the text, within dirty */
static void redraw(const GRECT *dirty, int y0, int y1, int with_text) {
	GRECT w, r, p;

	work_area(&w);
	wind_update(BEG_UPDATE);
	graf_mouse(M_OFF, NULL);
	wind_get_grect(win, WF_FIRSTXYWH, &r);
	while (r.g_w > 0 && r.g_h > 0) {
		if (clip(&r, dirty)) {
			p.g_x = w.g_x; p.g_y = w.g_y + y0 * zoom;
			p.g_w = W * zoom; p.g_h = (y1 - y0) * zoom;
			if (y1 > y0 && clip(&p, &r)) blit_vrt(&p, w.g_x, w.g_y);
			if (with_text) draw_text(&r);
		}
		wind_get_grect(win, WF_NEXTXYWH, &r);
	}
	graf_mouse(M_ON, NULL);
	wind_update(END_UPDATE);
}

static void open_window(int z) {
	GRECT d, b, w;

	if (win >= 0) {
		wind_close(win);
		wind_delete(win);
	}
	set_zoom(z);
	scale_rows(0, H);
	wind_get_grect(0, WF_WORKXYWH, &d);
	w.g_w = W * z < 320 + 48 ? 368 : W * z;
	w.g_h = H * z + TEXTLINES * charh + 4;
	if (w.g_w > d.g_w - 4) w.g_w = d.g_w - 4;
	/* a corner on a word boundary, where the VDI can be quickest */
	w.g_x = 16;
	w.g_y = d.g_y + 24;
	wind_calc_grect(WC_BORDER, NAME | CLOSER | MOVER, &w, &b);
	if (b.g_y + b.g_h > d.g_y + d.g_h) b.g_h = d.g_y + d.g_h - b.g_y;
	win = wind_create_grect(NAME | CLOSER | MOVER, &d);
	wind_set_str(win, WF_NAME, " sz81 GEM prototype ");
	wind_open_grect(win, &b);
}

/* ------------------------------------------------------------ measuring */

typedef void (*OP)(void);
static GRECT bench_w;

static void op_full(void) { scale_rows(0, H); blit_vrt(&bench_w, bench_w.g_x, bench_w.g_y); }
static void op_blit(void) { blit_vrt(&bench_w, bench_w.g_x, bench_w.g_y); }
static void op_band(void) {
	GRECT r = bench_w;

	r.g_y = bench_w.g_y + (112 * zoom + 8 * zoom <= bench_w.g_h ? 112 : 16) * zoom;
	r.g_h = 8 * zoom;
	scale_rows(112, 120);
	blit_vrt(&r, bench_w.g_x, bench_w.g_y);
}
static void op_chunky(void) {
	fv_invalidate();
	fv_render(picture, W, H, BPR, chunky, 16, zoom, 0x0000, 0xffff, 0, 1);
	blit_chunky(&bench_w, bench_w.g_x, bench_w.g_y);
}

/* milliseconds * 10 for one op, run for at least half a second */
static long measure(OP op) {
	long t0, t;
	long n = 0;

	t0 = ticks();
	while (ticks() == t0)
		;
	t0 = ticks();
	do {
		op();
		n++;
	} while ((t = ticks() - t0) < 100);
	return t * 50 / n;
}

static void line(int i, const char *s) {
	snprintf(text[i], sizeof(text[i]), "%.63s", s);
}

static void say(const char *s) {
	if (report) {
		fprintf(report, "%s\r\n", s);
		fflush(report);
	}
}

static void benchmark(void) {
	char s[96];
	int z, n = 1;
	GRECT d, all;

	if (!report) report = fopen("GEMPROTO.TXT", "w");
	memset(text, 0, sizeof(text));
	snprintf(s, sizeof(s), "ms a frame, %d planes   (20.0 = 50 a second)", planes);
	line(0, s);
	say(s);
	line(n, "zoom  scale+blit  blit  8 rows  fv+vro");
	say(text[n]);
	n++;
	for (z = 1; z <= 3; z++) {
		GRECT w;
		long full, blit, band, other = -1;
		char o[16] = "-", cut[24];

		open_window(z);
		work_area(&w);
		wind_get_grect(0, WF_WORKXYWH, &d);
		all.g_x = w.g_x; all.g_y = w.g_y; all.g_w = w.g_w; all.g_h = w.g_h;
		redraw(&all, 0, H, 1);
		bench_w.g_x = w.g_x; bench_w.g_y = w.g_y; bench_w.g_w = W * z; bench_w.g_h = H * z;
		/* too big for the screen: the part that shows (all rows are
		 * still scaled) */
		clip(&bench_w, &d);
		cut[0] = 0;
		if (bench_w.g_w < W * z || bench_w.g_h < H * z)
			snprintf(cut, sizeof(cut), " (shows %dx%d)", bench_w.g_w, bench_w.g_h);
		wind_update(BEG_UPDATE);
		graf_mouse(M_OFF, NULL);
		full = measure(op_full);
		blit = measure(op_blit);
		band = measure(op_band);
		if (planes == 16) {
			other = measure(op_chunky);
			snprintf(o, sizeof(o), "%ld.%ld", other / 10, other % 10);
		}
		graf_mouse(M_ON, NULL);
		wind_update(END_UPDATE);
		snprintf(s, sizeof(s), "%d     %6ld.%ld  %4ld.%ld  %4ld.%ld  %s%s", z,
			full / 10, full % 10, blit / 10, blit % 10, band / 10, band % 10, o, cut);
		line(n++, s);
		say(s);
		if (z == 1) {
			/* the corner between word boundaries */
			bench_w.g_x += 3;
			bench_w.g_w -= 8;
			wind_update(BEG_UPDATE);
			graf_mouse(M_OFF, NULL);
			full = measure(op_full);
			graf_mouse(M_ON, NULL);
			wind_update(END_UPDATE);
			snprintf(s, sizeof(s), "%d +3 pixels %4ld.%ld", z, full / 10, full % 10);
			line(n++, s);
			say(s);
		}
	}
}

/* ------------------------------------------------------------ main */

static void scroll(void) {
	unsigned char top[BPR];

	memcpy(top, picture, BPR);
	memmove(picture, picture + BPR, (H - 1) * BPR);
	memcpy(picture + (H - 1) * BPR, top, BPR);
}

static void status(void) {
	char s[96];

	snprintf(s, sizeof(s), "zoom %d  pretend %d ms/frame  frames %ld   ", zoom, busy_ms, frames);
	line(8, s);
	snprintf(s, sizeof(s), "clicks: AES %ld, polled %ld     ", aes_clicks, polled_clicks);
	line(9, s);
	line(10, "keys 1 2 3 zoom, n f g h load, b measure");
	line(11, "q quits");
}

int main(void) {
	short work_in[11], work_out[57], ext[57], d, msg[8];
	short mx, my, mb, ks, key, br, was_down = 0;
	int i, running = 1, quit_after = access("BENCHQ", 0) == 0, measure_again = 1;
	GRECT w;

	if (appl_init() < 0) return 1;
	vh = graf_handle(&charw, &charh, &d, &d);
	for (i = 0; i < 10; i++) work_in[i] = 1;
	work_in[10] = 2;
	v_opnvwk(work_in, &vh, work_out);
	vq_extnd(vh, 1, ext);
	planes = ext[4];
	graf_mouse(ARROW, NULL);
	tables();
	memcpy(picture, zxscreen, sizeof(picture));

	while (running) {
		if (measure_again) {
			measure_again = 0;
			benchmark();
			open_window(2);
			work_area(&w);
			status();
			redraw(&w, 0, H, 1);
			if (quit_after) break;
		}
		/* one pretended frame: the emulator's time, then the new picture */
		if (busy_ms) {
			long t = ticks() + busy_ms / 5;

			while (ticks() < t)
				;
		}
		scroll();
		scale_rows(0, H);
		frames++;
		if (busy_ms || frames % 25 == 0) status();
		work_area(&w);
		redraw(&w, 0, H, busy_ms || frames % 25 == 0);

		/* the AES: with time to spare wait for the next frame in it, as
		 * sz81's atari_idle() does, else only ask */
		i = evnt_multi(MU_MESAG | MU_KEYBD | MU_BUTTON | MU_TIMER, 1, 1, 1,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, msg, busy_ms >= 20 ? 0 : 20 - busy_ms,
			&mx, &my, &mb, &ks, &key, &br);
		if (i & MU_BUTTON) {
			aes_clicks++;
			do graf_mkstate(&mx, &my, &mb, &ks);
			while (mb & 1);
			was_down = 0;
			polled_clicks++;
		} else {
			graf_mkstate(&mx, &my, &mb, &ks);
			if ((mb & 1) && !was_down) polled_clicks++;
			was_down = mb & 1;
		}
		if (i & MU_MESAG) {
			GRECT r;

			r.g_x = msg[4]; r.g_y = msg[5]; r.g_w = msg[6]; r.g_h = msg[7];
			if (msg[0] == WM_REDRAW) redraw(&r, 0, H, 1);
			else if (msg[0] == WM_TOPPED) wind_set(msg[3], WF_TOP, 0, 0, 0, 0);
			else if (msg[0] == WM_MOVED) wind_set_grect(msg[3], WF_CURRXYWH, &r);
			else if (msg[0] == WM_CLOSED || msg[0] == AP_TERM) running = 0;
		}
		if (i & MU_KEYBD) {
			int c = key & 0xff;

			if (c == 'q' || c == 'Q' || c == 17) running = 0;
			if (c >= '1' && c <= '3') {
				open_window(c - '0');
				status();
			}
			if (c == 'n') busy_ms = 0;
			if (c == 'f') busy_ms = 20;
			if (c == 'g') busy_ms = 100;
			if (c == 'h') busy_ms = 700;
			if (c == 'b') measure_again = 1;
		}
	}
	if (quit_after) evnt_timer(4000);
	if (report) fclose(report);
	if (win >= 0) {
		wind_close(win);
		wind_delete(win);
	}
	v_clsvwk(vh);
	appl_exit();
	return 0;
}
