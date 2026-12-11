/* native.c - the native Atari front end, without SDL: the main program, the
 * keyboard and joystick events into the emulated keyboard, the picture,
 * notifications and the other things the shared code asks of a front end
 * (see emu.h). GEM windows are in native_gem.c, the menu and the dialogs in
 * atari.c. This file has no GEM calls, so the Mac test builds it too.
 *
 * What sz81 draws itself under SDL (virtual keyboard, control bar, options
 * pages, load screen) is not here: the GEM front end replaces it. */

#include "sz81.h"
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
 * Key and joystick events                                                 *
 ***************************************************************************/
/* atari.c turns the keyboard and joystick into events (keys.h) and pushes them;
 * keyboard_update() below takes them out again */

#define QUEUE 128

static InputEvent queue[QUEUE];
static int queue_in, queue_out;
static KeyMod mod_state;
static char caption[64] = "sz81";

int push_event(InputEvent *event) {
	int next = (queue_in + 1) % QUEUE;

	if (next == queue_out) return -1;	/* full: drop it */
	queue[queue_in] = *event;
	queue_in = next;
	return 0;
}

int poll_event(InputEvent *event) {
	if (queue_out == queue_in) return 0;
	if (event) *event = queue[queue_out];
	queue_out = (queue_out + 1) % QUEUE;
	return 1;
}

KeyMod key_get_mods(void) { return mod_state; }
void key_set_mods(KeyMod mod) { mod_state = mod; }
uint8_t get_app_state(void) { return nv_focus() ? APP_INPUTFOCUS : 0; }

void set_caption(const char *title, const char *icon) {
	(void)icon;
	snprintf(caption, sizeof(caption), "%s", title);
}

/***************************************************************************
 * Notifications                                                           *
 ***************************************************************************/
/* sz81's pop-up messages are shown in the window's title for their time */

static char note[72];
static uint32_t note_until;

int notification_show(int funcid, struct Notification *notification) {
	if (funcid == NOTIFICATION_SHOW && notification != NULL) {
		snprintf(note, sizeof(note), "%s: %s", notification->title, notification->text);
		note_until = get_ticks() + notification->timeout;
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

	if (note[0] && (long)(get_ticks() - note_until) >= 0) note[0] = 0;
	snprintf(title, sizeof(title), " %s%s%s%s%s ", caption,
		emulator.paused ? " - Paused" : "", note[0] ? " - " : "", note, "");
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
		emulator.autoload = TRUE;
		emulator_reset();
	}
}

void toggle_sstate_state(int mode) {
	(void)atari_sstate_dialog(mode);
}

/* As sz81's own (in its former SDL front end): a held key is pushed again after a delay,
 * then at an interval; here only the volume keys ask for it */
void key_repeat_manager(int funcid, InputEvent *event, int eventid) {
	static int interval = 0, last_eventid = 0, init = TRUE;
	static InputEvent repeatevent;
		
	if (init) {
		init = FALSE;
		key_repeat_manager(KRM_FUNC_RELEASE, NULL, 0);
	}

	if (funcid == KRM_FUNC_RELEASE) {
		repeatevent.type = EV_NONE;
		last_eventid = eventid;
		/* Reset to the initial delay (* 2 as this is currently running at half the emulation Hz) */
		interval = key_repeat.delay / emulator.speed / 2;
		/* When interval is 1 there can be some odd behaviour, presumably
		 * because the event queue is being flooded with presses and so
		 * I'm limiting it to 2 which stops this happening. At the default
		 * emulation speed of 50Hz and with this running at half that, 2
		 * equates to 80ms */
		if (interval < 2) interval = 2;
	} else if (funcid == KRM_FUNC_TICK) {
		if (repeatevent.type != EV_NONE) {
			if (--interval <= 0) {
				/* Reset the interval (* 2 as this is currently running at half the emulator Hz) */
				interval = key_repeat.interval / emulator.speed / 2;
				if (interval < 2) interval = 2;	/* See note above about this */
				push_event(&repeatevent);
			}
		}
	} else if (funcid == KRM_FUNC_REPEAT) {
		if (last_eventid != eventid)
			key_repeat_manager(KRM_FUNC_RELEASE, NULL, eventid);
		repeatevent = *event;
	}
}

int video_setmode(void) {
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
			video.scale, emulator.invert ? colours.emu_bg : colours.emu_fg,
			emulator.invert ? colours.emu_fg : colours.emu_bg)) {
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
		emulator.invert ? colours.emu_bg : colours.emu_fg,
		emulator.invert ? colours.emu_fg : colours.emu_bg);
}

/***************************************************************************
 * Keyboard and Joystick                                                   *
 ***************************************************************************/

static void volume_step(int by) {
	struct Notification n;

	if (by < 0 ? audio.volume <= 0 : audio.volume >= 128) return;
	audio.volume += by;
	if (audio.state && (audio.device == DEVICE_QUICKSILVA ||
			audio.device == DEVICE_ZONX))
		sound_ay_setvol();
	strcpy(n.title, "Sound");
	sprintf(n.text, "Volume:%i", audio.volume);
	n.timeout = NOTIFICATION_TIMEOUT_750;
	notification_show(NOTIFICATION_SHOW, &n);
	rcfile.rewrite = TRUE;
}

/* The keys sz81 uses itself, as its manage_all_input(). event: the one
 * that brought the key, for the repeat */
static void control_key(int sym, int pressed, InputEvent *event) {
	if (sym == KEY_MINUS || sym == KEY_EQUALS) {
		if (pressed) {
			key_repeat_manager(KRM_FUNC_REPEAT, event, sym);
			volume_step(sym == KEY_MINUS ? -2 : 2);
		} else {
			key_repeat_manager(KRM_FUNC_RELEASE, NULL, 0);
		}
		return;
	}
	if (!pressed) return;
	switch (sym) {
		case KEY_F1:		/* the keyboard window */
		case KEY_F2:		/* the settings */
			atari_function_key(sym);
			break;
		case KEY_F3:
			toggle_ldfile_state();
			break;
		case KEY_F4:
			toggle_sstate_state(SSTATE_MODE_SAVE);
			break;
		case KEY_F5:
			toggle_sstate_state(SSTATE_MODE_LOAD);
			break;
		case KEY_F8:
			emulator.invert = !emulator.invert;
			rcfile.rewrite = TRUE;
			refresh_screen = 1;
			break;
		case KEY_F10:
			emulator_exit();
			break;
		case KEY_F12:
			emulator_reset();
			break;
		case KEY_PAUSE:
			toggle_emulator_paused(FALSE);
			break;
		case KEY_PRINT:
			save_screenshot();
			break;
		case KEY_ESCAPE:
			if (emulator.paused) toggle_emulator_paused(FALSE);
			break;
	}
}

/* The events into keyboard_buffer[], through the remappings. As sz81's
 * keyboard_update(): only every other call, and one change of the buffer a
 * call, so that the emulated machine can follow */
int keyboard_update(void) {
	static int skip = TRUE, started;
	InputEvent event;
	int device, id, mod_id, state, count;

	if (!started) {		/* nothing from before the first frame */
		started = TRUE;
		while (poll_event(&event))
			;
	}

	if ((skip = !skip)) return FALSE;
	key_repeat_manager(KRM_FUNC_TICK, NULL, 0);
	while (poll_event(&event)) {
		device = id = mod_id = state = UNDEFINED;
		switch (event.type) {
			case EV_KEYUP:
			case EV_KEYDOWN:
				device = DEVICE_KEYBOARD;
				id = event.key.keysym.sym;
				state = event.key.state;
				break;
			case EV_JOYBUTTONUP:
			case EV_JOYBUTTONDOWN:
				device = DEVICE_JOYSTICK;
				id = event.jbutton.button;
				state = event.jbutton.state;
				break;
			case EV_QUIT:
				device = DEVICE_KEYBOARD;
				id = KEY_F10;
				state = EV_PRESSED;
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
		control_key(id, state == EV_PRESSED, &event);
		keyboard_buffer[id] = state == EV_PRESSED ? EV_PRESSED : EV_RELEASED;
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
	if (com_line_process(argc, argv)) return 1;
	initdisplay();
	if (video_setmode()) return 1;
	/* The keyboard, and the joystick (atari.c reads port 1); the Mac test
	 * has none */
	#ifndef SZ81_HOST
		emu_remaps_init(TRUE, "Joystick port 1");
	#else
		emu_remaps_init(FALSE, "");
	#endif
	rcfile_read();
	atari_palette_load(NULL);
	if (zxroms_init()) {
		nv_alert("[3][sz81 cannot read its ROMs.|They belong in the data folder|next to the program.][ Quit ]");
		return 1;
	}
	emu_settings_monitor();

	while (interrupted != INTERRUPT_EMULATOR_EXIT) {
		interrupted = 0;
		setDisplayBoundaries();
		zxprinter_init();
		initmem();
			if (sound) sound_init();
		mainloop();
			if (sound_enabled) {
				sound_end();
				sound_reset();
			}
		zxpclose();
		z80_reset();
		common_reset();
	}
	return 0;
}
