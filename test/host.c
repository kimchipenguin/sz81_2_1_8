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
#include <SDL/SDL.h>
#include "sdl.h"
#include "common.h"
#include "sound.h"
#include "z80.h"
#include "sdl_engine.h"
#include "atari.h"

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
	surf = fnv(surf, video.screen->pixels, (size_t)video.screen->pitch * video.screen->h);
	printf("poll %ld picture %016llx surface %016llx %dx%d sound %016llx %ld/%ld model %d ram %d\n",
		polls, (unsigned long long)pic, (unsigned long long)surf,
		video.screen->w, video.screen->h, (unsigned long long)sound_hash,
		sound_loud, sound_samples, *sdl_emulator.model, sdl_emulator.ramsize);
	/* What the settings switched in the core */
	printf("poll %ld core wrx %d qsudg %d chr128 %d m1not %d lowram %d ay %d type %d vsync %d stereo %d acb %d invert %d\n",
		polls, useWRX, useQSUDG, chr128, m1not, LowRAM, sound_ay, sound_ay_type,
		sound_vsync, sound_stereo, sound_stereo_acb, sdl_emulator.invert);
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
void atari_audio_probe(void) { }
void atari_audio_diagnose(void) { }
void atari_palette_load(const char *program) { (void)program; }
void atari_gem_exit(void) { }
int atari_sstate_dialog(int mode) { (void)mode; return 0; }

/* ------------------------------------------------------------------ main */

#undef main
int SDL_main(int argc, char *argv[]);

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
