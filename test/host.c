/* host.c - the test net: the whole of sz81 on the Mac, driven by a script
 *
 * Built with -DPLATFORM_ATARI, so it runs the code paths of the Atari
 * build; this file stands in for atari.c, and replaces the SDL calls that
 * depend on time or an audio device, so a run is repeatable. See
 * host_test.sh and readme.txt.
 *
 * Script lines: <poll> <command> [arguments]. A "poll" is one call of
 * check_events(), i.e. one emulated frame (also while sz81 holds the
 * emulator for a dialog).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <dirent.h>
#include <zlib.h>
#include <SDL/SDL.h>
#include "sdl.h"
#include "common.h"
#include "sound.h"
#include "z80.h"
#include "sdl_engine.h"
#include "atari.h"
#include "emu_sound.h"
#ifdef SZ81_NATIVE	/* the native front end: no SDL at all */
#include "native.h"
#include "chroma.h"
int get_filename_next_highest(char *dir, char *format);
#endif

extern int signal_int_flag;
extern unsigned char *const scrnbmp;

static long polls;
static uint64_t sound_hash = 1469598103934665603ULL;
static long sound_samples, sound_loud;

static uint64_t fnv(uint64_t h, const void *p, size_t n) {
	const unsigned char *c = p;

	while (n--) h = (h ^ *c++) * 1099511628211ULL;
	return h;
}

/* ------------------------------------------------------- SDL, made steady */

Uint32 SDL_GetTicks(void) { return (Uint32)(polls * 20); }
void SDL_Delay(Uint32 ms) { (void)ms; signal_int_flag = 1; }
#ifdef SZ81_NATIVE
/* instead of atari_sound.c: the samples stay as sz81 makes them */
void front_sound_lock(int on) { (void)on; }
int sdl_sound_init(int freq, int *stereo, int *sixteenbit) {
	(void)stereo;
	emu_sound_flush();
	emu_sound_opened(freq);
	*sixteenbit = 0;
	return 0;
}
void sdl_sound_end(void) { emu_sound_closed(); }
/* instead of native_gem.c */
int nv_init(void) { return 1; }
void nv_desktop(int *w, int *h) { *w = 1024; *h = 768; }
int nv_open_window(int width, int height, int scale) { (void)width; (void)height; (void)scale; return 1; }
void nv_picture(const unsigned char *bmp, const unsigned char *chroma, int width,
	int height, int stride, int scale, unsigned long ink, unsigned long paper) {
	(void)bmp; (void)chroma; (void)width; (void)height; (void)stride; (void)scale; (void)ink; (void)paper;
}
void nv_title(const char *title) { (void)title; }
int nv_focus(void) { return 1; }
void nv_pump(void) { }
void nv_alert(const char *text) { printf("alert %s\n", text); }
void nv_exit(void) { }
void atari_function_key(int sym) { printf("function key %d\n", sym == SDLK_F1 ? 1 : 2); }
#else
int SDL_SetTimer(Uint32 interval, SDL_TimerCallback callback) {
	(void)interval; (void)callback;
	return 0;
}
int SDL_OpenAudio(SDL_AudioSpec *desired, SDL_AudioSpec *obtained) {
	if (obtained) *obtained = *desired;
	return 0;
}
void SDL_PauseAudio(int on) { (void)on; }
void SDL_LockAudio(void) { }
void SDL_UnlockAudio(void) { }
void SDL_CloseAudio(void) { }
#endif

/* What the audio callback would have played since the last poll */
static void sound_drain(void) {
	while (sdl_sound.buffer_start != sdl_sound.buffer_end) {
		unsigned char s = sdl_sound.buffer[sdl_sound.buffer_start];

		sound_hash = fnv(sound_hash, &s, 1);
		sound_samples++;
		if (s != 128 && s != 0) sound_loud++;
		sdl_sound.buffer_start = (sdl_sound.buffer_start + 1) % SOUND_BUFFER_SIZE;
	}
}

/* ------------------------------------------------------------ the script */

#define MAXCMD 600
static struct { long poll; char line[160]; } cmds[MAXCMD];
static int ncmds, next_cmd;
static char file_request[256];

static const struct { const char *name; SDLKey sym; } keys[] = {
	{ "return", SDLK_RETURN }, { "space", SDLK_SPACE }, { "shift", SDLK_LSHIFT },
	{ "period", SDLK_PERIOD }, { "up", SDLK_UP }, { "down", SDLK_DOWN },
	{ "left", SDLK_LEFT }, { "right", SDLK_RIGHT }, { "backspace", SDLK_BACKSPACE },
	{ "escape", SDLK_ESCAPE }, { "minus", SDLK_MINUS }, { "equals", SDLK_EQUALS },
	{ "f1", SDLK_F1 }, { "f2", SDLK_F2 }, { "f4", SDLK_F4 }, { "f5", SDLK_F5 },
	{ "f8", SDLK_F8 }, { "f12", SDLK_F12 },
};

static SDLKey key_sym(const char *s) {
	unsigned i;

	if (strlen(s) == 1) return (SDLKey)s[0];
	for (i = 0; i < sizeof(keys) / sizeof(*keys); i++)
		if (!strcmp(s, keys[i].name)) return keys[i].sym;
	fprintf(stderr, "host: unknown key %s\n", s);
	exit(2);
}

static void push_key(SDLKey sym, int down) {
	SDL_Event e;

	memset(&e, 0, sizeof(e));
	e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
	e.key.state = down ? SDL_PRESSED : SDL_RELEASED;
	e.key.keysym.sym = sym;
	SDL_PushEvent(&e);
}

static void check(void) {
	uint64_t seed = 1469598103934665603ULL;
	int y, bytes = disp.width / 8;
	uint64_t pic = seed, surf = seed;

	for (y = 0; y < disp.height; y++)
		pic = fnv(pic, scrnbmp + y * disp.stride_byte, bytes);
#ifndef SZ81_NATIVE
	surf = fnv(surf, video.screen->pixels, (size_t)video.screen->pitch * video.screen->h);
#endif
	printf("poll %ld picture %016llx surface %016llx %dx%d sound %016llx %ld/%ld model %d ram %d\n",
		polls, (unsigned long long)pic, (unsigned long long)surf,
#ifndef SZ81_NATIVE
		video.screen->w, video.screen->h,
#else
		0, 0,
#endif
		(unsigned long long)sound_hash,
		sound_loud, sound_samples, *sdl_emulator.model, sdl_emulator.ramsize);
	if (chromamode) {		/* the colour bytes with the picture */
		uint64_t col = 1469598103934665603ULL;
		int y;

		for (y = 0; y < disp.height; y++)
			col = fnv(col, scrnbmpc + y * disp.stride_byte, disp.width / 8);
		printf("poll %ld chroma %d colours %016llx\n", polls, chromamode,
			(unsigned long long)col);
	}
	/* What the settings switched in the core */
	printf("poll %ld core wrx %d qsudg %d chr128 %d m1not %d lowram %d ay %d type %d vsync %d stereo %d acb %d invert %d\n",
		polls, useWRX, useQSUDG, chr128, m1not, LowRAM, sound_ay, sound_ay_type,
		sound_vsync, sound_stereo, sound_stereo_acb, sdl_emulator.invert);
}

static unsigned long be32(const unsigned char *p) {
	return (unsigned long)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

/* The newest screenshot against the surface it was taken of: every pixel */
static void screenshot_compare(void) {
	static unsigned char file[1 << 20], comp[1 << 20], raw[1 << 22];
	char name[300], best[64] = "";
	unsigned char plte[3 * 16] = { 0 };
	int depth = 1;
	unsigned long n, pos = 8, clen = 0, w = 0, h = 0;
	uLongf rawlen = sizeof(raw);
	struct dirent *d;
	DIR *dir = opendir("local/scnsht");
	long x, y, bad = 0;
	FILE *f;

	while (dir && (d = readdir(dir)))
		if (strstr(d->d_name, ".png") && strcmp(d->d_name, best) > 0)
			snprintf(best, sizeof(best), "%s", d->d_name);
	if (dir) closedir(dir);
	snprintf(name, sizeof(name), "local/scnsht/%s", best);
	if (!best[0] || !(f = fopen(name, "rb"))) { printf("poll %ld screenshot missing\n", polls); return; }
	n = fread(file, 1, sizeof(file), f);
	fclose(f);
	while (pos + 12 <= n) {
		unsigned long len = be32(file + pos);
		const unsigned char *data = file + pos + 8;

		if (!memcmp(file + pos + 4, "IHDR", 4)) {
			w = be32(data); h = be32(data + 4);
			depth = data[8];
			if ((depth != 1 && depth != 4) || data[9] != 3) w = 0;
		} else if (!memcmp(file + pos + 4, "PLTE", 4) && len <= sizeof(plte))
			memcpy(plte, data, len);
		else if (!memcmp(file + pos + 4, "IDAT", 4)) { memcpy(comp + clen, data, len); clen += len; }
		if (be32(data + len) != crc32(0, file + pos + 4, len + 4)) bad++;
		pos += len + 12;
	}
	if (!w || uncompress(raw, &rawlen, comp, clen) != Z_OK || rawlen != h * (1 + (w * depth + 7) / 8) ||
#ifndef SZ81_NATIVE
		(long)w != video.screen->w || (long)h > video.screen->h) {
#else
		(long)w != disp.width * video.scale || (long)h != disp.height * video.scale) {
#endif
		printf("poll %ld screenshot %s unreadable or %lux%lu\n", polls, best, w, h);
		return;
	}
	for (y = 0; y < (long)h; y++)
		for (x = 0; x < (long)w; x++) {
			int bit = (raw[y * (1 + (w * depth + 7) / 8) + 1 + x * depth / 8] >>
				(8 - depth - x * depth % 8)) & ((1 << depth) - 1);
#ifdef SZ81_NATIVE
			/* against the ZX picture itself, and its two colours */
			long sx = x / video.scale, sy = y / video.scale;
			int want = (scrnbmp[sy * disp.stride_byte + sx / 8] >> (7 - sx % 8)) & 1;
			Uint32 ink = sdl_emulator.invert ? colours.emu_bg : colours.emu_fg;
			Uint32 pap = sdl_emulator.invert ? colours.emu_fg : colours.emu_bg;
			Uint32 rgb = (Uint32)plte[bit * 3] << 16 | plte[bit * 3 + 1] << 8 | plte[bit * 3 + 2];

			if (chromamode) {
				unsigned char c = scrnbmpc[sy * disp.stride_byte + sx / 8];

				want = want ? c & 15 : c >> 4;
				rgb = (Uint32)plte[bit * 3] << 16 | plte[bit * 3 + 1] << 8 | plte[bit * 3 + 2];
				if (depth != 4 || bit != want || rgb != chroma_rgb[want]) bad++;
			} else if (bit != want || rgb != (bit ? ink : pap)) bad++;
#else
			unsigned char *px = (unsigned char *)video.screen->pixels + y * video.screen->pitch +
				x * video.screen->format->BytesPerPixel;
			Uint32 v = video.screen->format->BytesPerPixel == 2 ? *(Uint16 *)px : *(Uint32 *)px;
			Uint32 want = SDL_MapRGB(video.screen->format, plte[bit * 3], plte[bit * 3 + 1], plte[bit * 3 + 2]);

			if (v != want) bad++;
#endif
		}
	printf("poll %ld screenshot %s %lux%lu differing pixels %ld\n", polls, best, w, h, bad);
}

static void run_command(const char *line) {
	char cmd[32] = "", a[128] = "", b[32] = "";
	int n = sscanf(line, "%31s %127s %31s", cmd, a, b);

	if (n < 1) return;
	if (!strcmp(cmd, "check")) {
		check();
	} else if (!strcmp(cmd, "key")) {		/* key <name> down|up */
		push_key(key_sym(a), !strcmp(b, "down"));
	} else if (!strcmp(cmd, "joy")) {		/* joy <button> down|up */
		SDL_Event e;

		memset(&e, 0, sizeof(e));
		e.type = !strcmp(b, "down") ? SDL_JOYBUTTONDOWN : SDL_JOYBUTTONUP;
		e.jbutton.button = atoi(a);
		e.jbutton.state = !strcmp(b, "down") ? SDL_PRESSED : SDL_RELEASED;
		SDL_PushEvent(&e);
	} else if (!strcmp(cmd, "load")) {		/* load <file>, as File > Open */
		snprintf(file_request, sizeof(file_request), "%s", a);
		toggle_ldfile_state();
	} else if (!strcmp(cmd, "savestate")) {		/* savestate <slot 0-8> */
		save_state_dialog_slots_populate();	/* makes the folders */
		printf("savestate %s -> %d\n", a, sdl_save_file(atoi(a), SAVE_FILE_METHOD_STATESAVE));
	} else if (!strcmp(cmd, "loadstate")) {
		save_state_dialog_slots_populate();
		printf("loadstate %s -> %d\n", a, sdl_load_file(atoi(a), LOAD_FILE_METHOD_STATELOAD));
		refresh_screen = 1;
	} else if (!strcmp(cmd, "set")) {		/* set <setting> <value> */
		int v = atoi(b);

		if (!strcmp(a, "model")) *sdl_emulator.model = v;
		else if (!strcmp(a, "ram")) sdl_emulator.ramsize = v;
		else if (!strcmp(a, "m1not")) sdl_emulator.m1not = v;
		else if (!strcmp(a, "wrx")) sdl_emulator.wrx = v;
		else if (!strcmp(a, "chrgen")) sdl_emulator.chrgen = v;
		else if (!strcmp(a, "invert")) sdl_emulator.invert = v;
		else if (!strcmp(a, "frameskip")) sdl_emulator.frameskip = v;
		else if (!strcmp(a, "device")) sdl_sound.device = v;
		else if (!strcmp(a, "stereo")) sdl_sound.stereo = v;
		else if (!strcmp(a, "volume")) sdl_sound.volume = v;
		else if (!strcmp(a, "repeat")) sdl_key_repeat.delay = v;
		else { fprintf(stderr, "host: unknown setting %s\n", a); exit(2); }
		rcfile.rewrite = TRUE;
	} else if (!strcmp(cmd, "poke")) {		/* poke <address> <byte,byte,...> */
		int addr = atoi(a);
		char *p = strchr(strchr(line, ' ') + 1, ' ');

		while (p) {
			mem[addr++] = atoi(++p);
			p = strchr(p, ',');
		}
	} else if (!strcmp(cmd, "screenshot")) {
#ifndef SZ81_NATIVE
		/* Chroma's is taken from the surface by atari.c, not here */
		if (chromamode) return;
#endif
		save_screenshot();
		screenshot_compare();
	} else if (!strcmp(cmd, "reset")) {
		emulator_reset();
	} else if (!strcmp(cmd, "quit")) {
		emulator_exit();
	} else {
		fprintf(stderr, "host: unknown command %s\n", cmd);
		exit(2);
	}
}

/* ------------------------------------------------------ instead of atari.c */

char *atari_file_request_retval;

int atari_gem_driver(void) { return 1; }	/* a window: 240 lines */
int atari_aes_available(void) { return 1; }

char *atari_file_request(const char *title) {
	(void)title;
	return atari_file_request_retval = file_request[0] ? file_request : NULL;
}

void atari_poll(void) {
	sound_drain();
	polls++;
	while (next_cmd < ncmds && cmds[next_cmd].poll <= polls)
		run_command(cmds[next_cmd++].line);
	if (polls > 100000) {
		fprintf(stderr, "host: the script did not quit\n");
		exit(2);
	}
}

void atari_idle(int ms) { (void)ms; signal_int_flag = 1; }
int atari_save_png(SDL_Surface *surface, const char *filename) { (void)surface; (void)filename; return 0; }
void atari_sound_poll(void) { }
void atari_sound_hush(void) { }
void atari_palette_load(const char *program) { (void)program; }
void atari_gem_exit(void) { }
int atari_sstate_dialog(int mode) { (void)mode; return 0; }

/* ------------------------------------------------------------------ main */

#undef main
#ifdef SZ81_NATIVE
int sz81_main(int argc, char *argv[]);
#define SDL_main sz81_main
#else
int SDL_main(int argc, char *argv[]);
#endif

int main(int argc, char *argv[]) {
	static char *args[] = { "sz81", NULL };
	char line[200];
	FILE *f;
	long poll;
	int used;

	if (argc != 2 || !(f = fopen(argv[1], "r"))) {
		fprintf(stderr, "usage: sz81host <script>\n");
		return 2;
	}
	while (fgets(line, sizeof(line), f)) {
		line[strcspn(line, "\r\n")] = 0;
		if (line[0] == '#' || sscanf(line, "%ld %n", &poll, &used) < 1) continue;
		if (ncmds == MAXCMD) { fprintf(stderr, "host: script too long\n"); return 2; }
		cmds[ncmds].poll = poll;
		snprintf(cmds[ncmds].line, sizeof(cmds[ncmds].line), "%s", line + used);
		ncmds++;
	}
	fclose(f);
	setvbuf(stdout, NULL, _IOLBF, 0);
	return SDL_main(1, args);
}
