/* native.c - the native Atari front end, without SDL: the main program, the
 * keyboard and joystick events into the emulated keyboard, the picture,
 * notifications and the other things the shared code asks of a front end
 * (see emu.h). GEM windows are in native_gem.c, the menu and the dialogs in
 * atari.c. This file has no GEM calls, so the Mac test builds it too.
 *
 * What sz81 draws itself under SDL (virtual keyboard, control bar, options
 * pages, load screen) is not here: the GEM front end replaces it. */

#include "sdl_engine.h"
#include "emu.h"
#include "emu_sound.h"
#include "atari.h"
#include "pngmono.h"
#include "chroma.h"
#include "native.h"
#ifndef SZ81_HOST
#include <unistd.h>
#endif

/***************************************************************************
 * SDL's events, without SDL                                               *
 ***************************************************************************/
/* atari.c turns the keyboard and joystick into SDL events and pushes them;
 * keyboard_update() below takes them out again */

#define QUEUE 128

static SDL_Event queue[QUEUE];
static int queue_in, queue_out;
static SDLMod mod_state;
static char caption[64] = "sz81";

int SDL_PushEvent(SDL_Event *event) {
	int next = (queue_in + 1) % QUEUE;

	if (next == queue_out) return -1;	/* full: drop it */
	queue[queue_in] = *event;
	queue_in = next;
	return 0;
}

int SDL_PollEvent(SDL_Event *event) {
	if (queue_out == queue_in) return 0;
	if (event) *event = queue[queue_out];
	queue_out = (queue_out + 1) % QUEUE;
	return 1;
}

SDLMod SDL_GetModState(void) { return mod_state; }
void SDL_SetModState(SDLMod mod) { mod_state = mod; }
void SDL_SetEventFilter(SDL_EventFilter filter) { (void)filter; }
Uint8 SDL_GetAppState(void) { return nv_focus() ? SDL_APPINPUTFOCUS : 0; }
char *SDL_GetError(void) { return ""; }
int SDL_InitSubSystem(Uint32 flags) { (void)flags; return 0; }
void SDL_QuitSubSystem(Uint32 flags) { (void)flags; }

void SDL_WM_SetCaption(const char *title, const char *icon) {
	(void)icon;
	snprintf(caption, sizeof(caption), "%s", title);
}

/***************************************************************************
 * Notifications                                                           *
 ***************************************************************************/
/* sz81's pop-up messages are shown in the window's title for their time */

static char note[72];
static Uint32 note_until;

int notification_show(int funcid, struct Notification *notification) {
	if (funcid == NOTIFICATION_SHOW && notification != NULL) {
		snprintf(note, sizeof(note), "%s: %s", notification->title, notification->text);
		note_until = SDL_GetTicks() + notification->timeout;
	} else if (funcid == NOTIFICATION_KILL) {
		note[0] = 0;
	} else if (funcid == NOTIFICATION_ACTIVE) {
		return note[0] != 0;
	}
	return 0;
}

static void title_update(void) {
	static char shown[160];
	char title[160];

	if (note[0] && (long)(SDL_GetTicks() - note_until) >= 0) note[0] = 0;
	snprintf(title, sizeof(title), " %s%s%s%s%s ", caption,
		sdl_emulator.paused ? " - Paused" : "", note[0] ? " - " : "", note, "");
	if (strcmp(title, shown)) {
		strcpy(shown, title);
		nv_title(shown);
	}
}

/***************************************************************************
 * What the shared code asks of a front end                                *
 ***************************************************************************/

int get_active_component(void) { return COMP_EMU; }
void front_model_changed(void) { }	/* atari.c follows the model */
void front_before_exit(void) { }

void toggle_ldfile_state(void) {
	/* This will return NULL if the user cancelled */
	if ((atari_file_request_retval = atari_file_request("Load program")) != NULL) {
		load_file_dialog.method = LOAD_FILE_METHOD_FORCEDLOAD;
		sdl_emulator.autoload = TRUE;
		emulator_reset();
	}
}

void toggle_sstate_state(int mode) {
	(void)atari_sstate_dialog(mode);
}

/* As sz81's own (sdl_input.c): a held key is pushed again after a delay,
 * then at an interval; here only the volume keys ask for it */
void key_repeat_manager(int funcid, SDL_Event *event, int eventid) {
	static int interval = 0, last_eventid = 0, init = TRUE;
	static SDL_Event repeatevent;
		
	if (init) {
		init = FALSE;
		key_repeat_manager(KRM_FUNC_RELEASE, NULL, 0);
	}

	if (funcid == KRM_FUNC_RELEASE) {
		repeatevent.type = SDL_NOEVENT;
		last_eventid = eventid;
		/* Reset to the initial delay (* 2 as this is currently running at half the emulation Hz) */
		interval = sdl_key_repeat.delay / sdl_emulator.speed / 2;
		/* When interval is 1 there can be some odd behaviour, presumably
		 * because the event queue is being flooded with presses and so
		 * I'm limiting it to 2 which stops this happening. At the default
		 * emulation speed of 50Hz and with this running at half that, 2
		 * equates to 80ms */
		if (interval < 2) interval = 2;
	} else if (funcid == KRM_FUNC_TICK) {
		if (repeatevent.type != SDL_NOEVENT) {
			if (--interval <= 0) {
				/* Reset the interval (* 2 as this is currently running at half the emulator Hz) */
				interval = sdl_key_repeat.interval / sdl_emulator.speed / 2;
				if (interval < 2) interval = 2;	/* See note above about this */
				SDL_PushEvent(&repeatevent);
			}
		}
	} else if (funcid == KRM_FUNC_REPEAT) {
		if (last_eventid != eventid)
			key_repeat_manager(KRM_FUNC_RELEASE, NULL, eventid);
		repeatevent = *event;
	}
}

int sdl_video_setmode(void) {
	return !nv_open_window(disp.width, disp.height, video.scale);
}

void save_screenshot(void) {
	char path[256], name[32];

	strcpy(path, LOCAL_DATA_DIR);
	strcatdelimiter(path);
	strcat(path, LOCAL_SCNSHT_DIR);
	strcatdelimiter(path);
	sprintf(name, "scnsht%04i.png", get_filename_next_highest(path, "scnsht%4d"));
	strcat(path, name);
	if (chromamode ?
		png_save_chroma(path, scrnbmp, scrnbmpc, disp.width, disp.height,
			disp.stride_byte, video.scale, chroma_rgb) :
		png_save_mono(path, scrnbmp, disp.width, disp.height, disp.stride_byte,
			video.scale, sdl_emulator.invert ? colours.emu_bg : colours.emu_fg,
			sdl_emulator.invert ? colours.emu_fg : colours.emu_bg)) {
		struct Notification n;

		fprintf(stderr, "%s: Cannot save screenshot %s\n", __func__, path);
		strcpy(n.title, "Screenshot");
		strcpy(n.text, "Failed");
		n.timeout = NOTIFICATION_TIMEOUT_1250;
		notification_show(NOTIFICATION_SHOW, &n);
	}
}

/***************************************************************************
 * Picture                                                                 *
 ***************************************************************************/
/* Once a frame (unless skipped), also while the emulator is held */

void update_scrn(void) {
	refresh_screen = 0;
	/* Settings that were changed: the machine, the sound */
	emu_settings_monitor();
	/* Chroma colours are not inverted */
	nv_picture(scrnbmp, chromamode ? scrnbmpc : NULL, disp.width, disp.height,
		disp.stride_byte, video.scale,
		sdl_emulator.invert ? colours.emu_bg : colours.emu_fg,
		sdl_emulator.invert ? colours.emu_fg : colours.emu_bg);
}

/***************************************************************************
 * Keyboard and Joystick                                                   *
 ***************************************************************************/

static void volume_step(int by) {
	struct Notification n;

	if (by < 0 ? sdl_sound.volume <= 0 : sdl_sound.volume >= 128) return;
	sdl_sound.volume += by;
	if (sdl_sound.state && (sdl_sound.device == DEVICE_QUICKSILVA ||
			sdl_sound.device == DEVICE_ZONX))
		sound_ay_setvol();
	strcpy(n.title, "Sound");
	sprintf(n.text, "Volume:%i", sdl_sound.volume);
	n.timeout = NOTIFICATION_TIMEOUT_750;
	notification_show(NOTIFICATION_SHOW, &n);
	rcfile.rewrite = TRUE;
}

/* The keys sz81 uses itself, as its manage_all_input(). event: the one
 * that brought the key, for the repeat */
static void control_key(int sym, int pressed, SDL_Event *event) {
	if (sym == SDLK_MINUS || sym == SDLK_EQUALS) {
		if (pressed) {
			key_repeat_manager(KRM_FUNC_REPEAT, event, sym);
			volume_step(sym == SDLK_MINUS ? -2 : 2);
		} else {
			key_repeat_manager(KRM_FUNC_RELEASE, NULL, 0);
		}
		return;
	}
	if (!pressed) return;
	switch (sym) {
		case SDLK_F1:		/* the keyboard window */
		case SDLK_F2:		/* the settings */
			atari_function_key(sym);
			break;
		case SDLK_F3:
			toggle_ldfile_state();
			break;
		case SDLK_F4:
			toggle_sstate_state(SSTATE_MODE_SAVE);
			break;
		case SDLK_F5:
			toggle_sstate_state(SSTATE_MODE_LOAD);
			break;
		case SDLK_F8:
			sdl_emulator.invert = !sdl_emulator.invert;
			rcfile.rewrite = TRUE;
			refresh_screen = 1;
			break;
		case SDLK_F10:
			emulator_exit();
			break;
		case SDLK_F12:
			emulator_reset();
			break;
		case SDLK_PAUSE:
			toggle_emulator_paused(FALSE);
			break;
		case SDLK_PRINT:
			save_screenshot();
			break;
		case SDLK_ESCAPE:
			if (sdl_emulator.paused) toggle_emulator_paused(FALSE);
			break;
	}
}

/* The events into keyboard_buffer[], through the remappings. As sz81's
 * keyboard_update(): only every other call, and one change of the buffer a
 * call, so that the emulated machine can follow */
int keyboard_update(void) {
	static int skip = TRUE, started;
	SDL_Event event;
	int device, id, mod_id, state, count;

	if (!started) {		/* nothing from before the first frame */
		started = TRUE;
		while (SDL_PollEvent(&event))
			;
	}

	if ((skip = !skip)) return FALSE;
	key_repeat_manager(KRM_FUNC_TICK, NULL, 0);
	while (SDL_PollEvent(&event)) {
		device = id = mod_id = state = UNDEFINED;
		switch (event.type) {
			case SDL_KEYUP:
			case SDL_KEYDOWN:
				device = DEVICE_KEYBOARD;
				id = event.key.keysym.sym;
				state = event.key.state;
				break;
			case SDL_JOYBUTTONUP:
			case SDL_JOYBUTTONDOWN:
				device = DEVICE_JOYSTICK;
				id = event.jbutton.button;
				state = event.jbutton.state;
				break;
			case SDL_QUIT:
				device = DEVICE_KEYBOARD;
				id = SDLK_F10;
				state = SDL_PRESSED;
				break;
		}
		if (device == UNDEFINED) continue;
		for (count = 0; count < MAX_CTRL_REMAPS; count++) {
			if (ctrl_remaps[count].device != UNDEFINED &&
				ctrl_remaps[count].components & COMP_EMU &&
				ctrl_remaps[count].device == device &&
				ctrl_remaps[count].id == id) {
				device = ctrl_remaps[count].remap_device;
				id = ctrl_remaps[count].remap_id;
				mod_id = ctrl_remaps[count].remap_mod_id;
				break;
			}
		}
		if (device != DEVICE_KEYBOARD || id < 0 || id >= MAX_KEYCODES) continue;
		control_key(id, state == SDL_PRESSED, &event);
		keyboard_buffer[id] = state == SDL_PRESSED ? SDL_PRESSED : SDL_RELEASED;
		if (mod_id >= 0 && mod_id < MAX_KEYCODES)
			keyboard_buffer[mod_id] = keyboard_buffer[id];
		return TRUE;
	}
	return FALSE;
}

/* Once a frame: the GEM side, the keys, the ZX keyboard matrix */
void check_events(void) {
	atari_poll();		/* menu bar, our other windows, IKBD keys */
	nv_pump();
	keyboard_update();
	emu_matrix_update();
	title_update();
}

/***************************************************************************
 * Main                                                                    *
 ***************************************************************************/

/* Under plain TOS the console is the screen: what sz81 prints there would
 * go across the desktop, so it goes into a file in the local folder. What
 * the user has to know is shown in the window's title or an alert */
static void console_to_log(void) {
#ifndef SZ81_HOST
	char path[256];

	if (!isatty(2)) return;		/* redirected already: leave it */
	strcpy(path, LOCAL_DATA_DIR);
	strcatdelimiter(path);
	strcat(path, "sz81.log");
	if (freopen(path, "w", stderr)) {
		setvbuf(stderr, NULL, _IONBF, 0);
		dup2(fileno(stderr), 1);	/* stdout into the same file */
	}
#endif
}

static void clean_up(void) {
	emu_cleanup();
	atari_gem_exit();	/* CF-Lib's part, before our appl_exit */
	nv_exit();
}

#ifndef SZ81_HOST
int main(int argc, char *argv[]) {
#else
int sz81_main(int argc, char *argv[]) {
#endif
	int w, h;

	emu_defaults();
	if (!nv_init()) {
		fprintf(stderr, "sz81 needs the AES\n");
		return 1;
	}
	/* A window, double size when the desktop has room for it */
	video.fullscreen = 0;
	atari_display_lines = 240;
	video.xres = DISPLAY_N_WIDTH;
	video.yres = DISPLAY_N_HEIGHT;
	video.scale = 1;
	nv_desktop(&w, &h);
	if (w >= DISPLAY_N_WIDTH * 2 + 32 && h >= DISPLAY_N_HEIGHT * 2 + 64) {
		video.xres = DISPLAY_N_WIDTH * 2;
		video.yres = DISPLAY_N_HEIGHT * 2;
		video.scale = 2;
	}
	atexit(clean_up);
	local_data_dir_init();
	console_to_log();
	if (sdl_com_line_process(argc, argv)) return 1;
	initdisplay();
	if (sdl_video_setmode()) return 1;
	/* The keyboard, and the joystick (atari.c reads port 1); the Mac test
	 * has none, as its SDL build */
	#ifndef SZ81_HOST
		emu_remaps_init(TRUE, "Joystick port 1");
	#else
		emu_remaps_init(FALSE, "");
	#endif
	sdl_rcfile_read();
	atari_palette_load(NULL);
	if (sdl_zxroms_init()) {
		nv_alert("[3][sz81 cannot read its ROMs.|They belong in the data folder|next to the program.][ Quit ]");
		return 1;
	}
	emu_settings_monitor();

	while (interrupted != INTERRUPT_EMULATOR_EXIT) {
		interrupted = 0;
		setDisplayBoundaries();
		sdl_zxprinter_init();
		initmem();
		#ifdef OSS_SOUND_SUPPORT
			if (sound) sound_init();
		#endif
		mainloop();
		#ifdef OSS_SOUND_SUPPORT
			if (sound_enabled) {
				sound_end();
				sound_reset();
			}
		#endif
		zxpclose();
		z80_reset();
		common_reset();
	}
	return 0;
}
