/* sz81 Copyright (C) 2007-2011 Thunor <thunorsif@hotmail.com>
 * 
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */

/* Includes */
#include "sdl_engine.h"
#include "emu.h"
#include "common.h"

/* Defines */

/* Emulator variables I require access to */
extern int zx80, ramsize;

/* Variables */

/* Function prototypes */
void clean_up_before_exit(void);


/***************************************************************************
 * SDL Initialise                                                          *
 ***************************************************************************/
/* Since this is the first function the emulator calls prior to
 * sdl_com_line_process (which could exit) many things are done here.
 * Firstly some variables are initialised with defaults, SDL is initialised
 * and then a window manager icon is loaded and a title set if the platform
 * requires it.
 * 
 * On exit: returns TRUE on error
 *          else FALSE */

int sdl_init(void) {
	int count;
	#if defined(PLATFORM_GP2X) || defined(PLATFORM_RISCOS)
	#elif defined(PLATFORM_ZAURUS)
	#else
		char filename[256];
	#endif
	
	/* Set-up a default video resolution depending on platform */
	#if defined(PLATFORM_GP2X)
		video.xres = 320; video.yres = 240; video.scale = 1;
		video.fullscreen = SDL_FULLSCREEN;
	#elif defined(PLATFORM_ZAURUS)
		video.xres = 640; video.yres = 480; video.scale = 2;
		video.fullscreen = SDL_FULLSCREEN;
	#elif defined(PLATFORM_ATARI)
		video.xres = DISPLAY_N_WIDTH; video.yres = DISPLAY_N_HEIGHT; video.scale = 1;
		video.fullscreen = SDL_FULLSCREEN;
	#else
		video.xres = DISPLAY_N_WIDTH * 2; video.yres = DISPLAY_N_HEIGHT * 2; video.scale = 2;
		video.fullscreen = FALSE;
	#endif

	/* All SDL pointers are initialised to NULL here since we could
	 * exit prematurely and we don't want to cause seg faults by
	 * freeing nothing. As long as they are NULL everything is fine */
	sdl_emulator.timer_id = NULL;
	control_bar.scaled = NULL;
	vkeyb.zx80original = vkeyb.zx81original = vkeyb.scaled = NULL;
	sz81icons.original = sz81icons.scaled = NULL;
	zx80font.original = zx81font.original = zx82font.original = NULL;
	for (count = 0; count < MAX_FONTS; count++)
		zx80font.scaled[count] = zx81font.scaled[count] = 
			zx82font.scaled[count] = NULL;
	joystick = NULL;
	wm_icon = NULL;

	/* Initialise everything to a default here that could possibly be
	 * overridden by a command line option or from an rcfile (emu_control.c) */
	emu_defaults();

	/* Initialise other things that need to be done before sdl_video_setmode */
	video.redraw = TRUE;
	vkeyb.state = FALSE;
	ctrl_remapper.state = FALSE;
	joy_cfg.state = FALSE;
	runtime_options[0].state = FALSE;
	runtime_options[0].text = runtime_options_text0;
	runtime_options[1].state = FALSE;
	runtime_options[1].text = runtime_options_text1;
	runtime_options[2].state = FALSE;
	runtime_options[2].text = runtime_options_text2;
	runtime_options[3].state = FALSE;
	runtime_options[3].text = runtime_options_text3;
	current_input_id = UNDEFINED;
	load_file_dialog.state = FALSE;
	load_file_dialog.dirlist = NULL;
	/* Populate the load file dialog's directory List */
	load_file_dialog_dirlist_populate(FALSE);
	save_state_dialog.state = FALSE;
	dialog.state = FALSE;
	dialog.flags = 0;
	dialog.title = "";	/* strlen doesn't like NULLs ;) */
	dialog.text[0] = NULL;

	/* Initialise SDL */
	if (SDL_Init(SDL_INIT_TIMER | SDL_INIT_AUDIO | SDL_INIT_VIDEO | SDL_INIT_JOYSTICK)) {
		fprintf(stderr, "%s: Cannot initialise SDL: %s", __func__,
			SDL_GetError());
		return TRUE;
	}

	atexit(clean_up_before_exit);

	#ifdef PLATFORM_ATARI
		/* Under a multitasking AES SDL uses its GEM driver, whose fullscreen
		 * mode paints over the other applications: open a window instead,
		 * at double size when the desktop has room for it */
		if (atari_gem_driver()) {
			const SDL_VideoInfo *info = SDL_GetVideoInfo();

			video.fullscreen = FALSE;
			atari_display_lines = 240;
			video.xres = DISPLAY_N_WIDTH; video.yres = DISPLAY_N_HEIGHT;
			if (info && info->current_w >= DISPLAY_N_WIDTH * 2 + 32 &&
				info->current_h >= DISPLAY_N_HEIGHT * 2 + 64) {
				video.xres = DISPLAY_N_WIDTH * 2; video.yres = DISPLAY_N_HEIGHT * 2;
				video.scale = 2;
			}
		}
	#endif

	/* Set WM icon and title if required for platform before
	 * setting a video mode as per SDL docs instructions */
	#if defined(PLATFORM_GP2X)
	#elif defined(PLATFORM_ZAURUS)
	#else
	#ifndef PLATFORM_RISCOS
		strcpy(filename, PACKAGE_DATA_DIR);
		strcatdelimiter(filename);
		strcat(filename, IMG_WM_ICON);

		/* Load the bitmap */
		if ((wm_icon = SDL_LoadBMP(filename)) == NULL) {
			fprintf(stderr, "%s: Cannot load window manager icon %s: %s\n",
				__func__, filename, SDL_GetError ());
		} else {
			SDL_WM_SetIcon (wm_icon, NULL);
		}
	#endif
		/* Set display window title */
		SDL_WM_SetCaption("sz81 "VERSION, "sz81");
	#endif

	/* Set-up the local data directory */
	local_data_dir_init();

	return FALSE;
}

/***************************************************************************
 * Component Executive                                                     *
 ***************************************************************************/
/* This function monitors program component state changes and if something
 * needs to be done as a result of a state change then it is managed from
 * here to keep things organised and to cut down on code duplication */

void sdl_component_executive(void) {
	static int active_components = 0;
	static int ctrl_remapper_state = FALSE;
	static int sdl_emulator_invert = 0;

	static int vkeyb_alpha = SDL_ALPHA_OPAQUE;
	static int vkeyb_autohide = FALSE;
	static int vkeyb_toggle_shift = FALSE;
	int found = FALSE;
	int count;

	/* Monitor control remapper's state */ 
	if (ctrl_remapper_state != ctrl_remapper.state) {
		ctrl_remapper_state = ctrl_remapper.state;
		if (ctrl_remapper.state) {
			ctrl_remapper.master_interval = CTRL_REMAPPER_INTERVAL / 
				sdl_emulator.speed / (sdl_emulator.frameskip + 1);
			ctrl_remapper.interval = 0;
		}
	}
	/* Manage control remapper's interval decrementing and resetting */
	if (ctrl_remapper.state && --ctrl_remapper.interval <= 0)
		ctrl_remapper.interval = ctrl_remapper.master_interval;

	/* Monitor vkeyb autohide, toggle_shift and invert changes
	 * i.e. the control bar icons with images that require toggling */
	if (vkeyb_autohide != vkeyb.autohide || vkeyb_toggle_shift != vkeyb.toggle_shift ||
		sdl_emulator_invert != sdl_emulator.invert) {
		vkeyb_autohide = vkeyb.autohide;
		sdl_emulator_invert = sdl_emulator.invert;
		if (vkeyb_toggle_shift != vkeyb.toggle_shift) {
			vkeyb_toggle_shift = vkeyb.toggle_shift;
			hotspots_vkeyb_shift_init();
		}
		control_bar_init();
		video.redraw = TRUE;
	}

	/* Monitor vkeyb alpha changes */
	if (vkeyb_alpha != vkeyb.alpha) {
		vkeyb_alpha = vkeyb.alpha;
		vkeyb_alpha_apply();
		video.redraw = TRUE;
	}

	/* Model, RAM, hi-res, character generator, sound: emu_control.c */
	emu_settings_monitor();

	/* Monitor emulator's state */
	if ((active_components & COMP_EMU) != (sdl_emulator.state * COMP_EMU)) {
		if (!sdl_emulator.state && load_selector_state) load_selector_state = FALSE;
		found = TRUE;
	}

	/* Monitor load selector's state */
	if ((active_components & COMP_LOAD) != (load_selector_state * COMP_LOAD)) {
		if (load_selector_state && vkeyb.state) vkeyb.state = FALSE;
		found = TRUE;
	}

	/* Monitor load file dialog's state */
	if ((active_components & COMP_LDFILE) != (load_file_dialog.state * COMP_LDFILE)) {
		if (load_file_dialog.state && vkeyb.state) vkeyb.state = FALSE;
		if (load_file_dialog.state)
			/* Resize hotspots and scrollbar to match new text */
			hotspots_resize(HS_GRP_LDFILE);
		video.redraw = TRUE;
		found = TRUE;
	}

	/* Monitor save state dialog's state */
	if ((active_components & COMP_SSTATE) != (save_state_dialog.state * COMP_SSTATE)) {
		if (save_state_dialog.state && vkeyb.state) vkeyb.state = FALSE;
		found = TRUE;
	}

	/* Monitor runtime options' state */
	for (count = 0; count < MAX_RUNTIME_OPTIONS; count++) {
		if ((active_components & (COMP_RUNOPTS0 << count)) !=
			(runtime_options[count].state * (COMP_RUNOPTS0 << count))) {
			if ((runtime_options_which() < MAX_RUNTIME_OPTIONS)) {
				if (vkeyb.state) vkeyb.state = FALSE;
				/* Update the joycfg text */
				set_joy_cfg_text(0);
				/* It's a runopts page change so don't reset PgUp/PgDn
				 * (this requires that we don't reset any key repeat) */
				keyboard_buffer_reset(FALSE, SDLK_PAGEUP, SDLK_PAGEDOWN);
				/* Update hotspot states */
				hotspots_update();
			} else {
				/* It's a runopts exit so use the normal code below */
				video.redraw = TRUE;
				found = TRUE;
			}
			break;
		}
	}

	/* Monitor virtual keyboard's state */
	if ((active_components & COMP_VKEYB) != (vkeyb.state * COMP_VKEYB)) {
		if (!vkeyb.state) video.redraw = TRUE;
		found = TRUE;
	}

	/* Monitor dialog's state */
	if ((active_components & COMP_DIALOG) != (dialog.state * COMP_DIALOG)) {
		if (dialog.state)
			/* Resize hotspots to match new dialog */
			hotspots_resize(HS_GRP_DIALOG);
		video.redraw = TRUE;
		found = TRUE;
	}

	if (found) {
		keyboard_buffer_reset(FALSE, 0, 0);
		key_repeat_manager(KRM_FUNC_RELEASE, NULL, 0);
		/* Update hotspot states */
		hotspots_update();
	}

	/* Maintain a copy of current program component states  */
	active_components = 0;
	if (sdl_emulator.state) active_components |= COMP_EMU;
	if (load_selector_state) active_components |= COMP_LOAD;
	if (vkeyb.state) active_components |= COMP_VKEYB;
	if (runtime_options_which() < MAX_RUNTIME_OPTIONS)
		active_components |= COMP_RUNOPTS0 << runtime_options_which();
	if (load_file_dialog.state) active_components |= COMP_LDFILE;
	if (save_state_dialog.state) active_components |= COMP_SSTATE;
	if (dialog.state) active_components |= COMP_DIALOG;

}

/***************************************************************************
 * Get Active Component                                                    *
 ***************************************************************************/
/* This returns the main currently active component.
 * 
 * COMP_DIALOG will be active above another active component so this needs
 * to be detected first.
 * 
 * COMP_EMU is inactive when another fullscreen component is covering it but
 * not when the vkeyb or save state dialog is active, so COMP_EMU's state
 * should be detected last otherwise it can override something else */

int get_active_component(void) {
	int retval;

	if (dialog.state) {
		retval = COMP_DIALOG;
	} else if (runtime_options_which() < MAX_RUNTIME_OPTIONS) {
		retval = COMP_RUNOPTS0 << runtime_options_which();
	} else if (save_state_dialog.state) {
		retval = COMP_SSTATE;
	} else if (load_file_dialog.state) {
		retval = COMP_LDFILE;
	} else if (vkeyb.state) {
		retval = COMP_VKEYB;
	} else if (load_selector_state) {
		retval = COMP_LOAD;
	} else if (sdl_emulator.state) {
		retval = COMP_EMU;
	} else {
		retval = 0;
	}

	return retval;
}

/***************************************************************************
 * Runtime Options Which                                                   *
 ***************************************************************************/
/*  On exit: returns 0 to MAX_RUNTIME_OPTIONS-1 if one of the
 *               COMP_RUNOPTSx is active
 *           returns MAX_RUNTIME_OPTIONS if none of them are active */

int runtime_options_which(void) {
	int count;
	
	for (count = 0; count < MAX_RUNTIME_OPTIONS; count++)
		if (runtime_options[count].state) break;
	
	return count;
}

/***************************************************************************
 * Timer Initialise                                                        *
 ***************************************************************************/

#ifdef PLATFORM_ATARI
/* The MiNT SDL has no threads, so SDL_AddTimer always fails there;
 * the single SDL_SetTimer alarm is polled from SDL_Delay instead */
static Uint32 emulator_alarm(Uint32 interval) {
	return emulator_timer(interval, NULL);
}
#endif

void sdl_timer_init(void) {
	/* Create a 10ms timer */
	#ifdef PLATFORM_ATARI
		SDL_SetTimer (10, emulator_alarm);
	#else
		sdl_emulator.timer_id = SDL_AddTimer (10, emulator_timer, NULL);
	#endif
}

/***************************************************************************
 * Front End Hooks                                                         *
 ***************************************************************************/
/* What emu_control.c asks of the front end (see emu.h) */

void front_model_changed(void) {
	/* Change the virtual keyboard */
	vkeyb_init();
	/* Repopulate the load file dialog's directory list */
	load_file_dialog_dirlist_populate(FALSE);
	/* Resize relevant hotspots */
	hotspots_resize(HS_GRP_VKEYB | HS_GRP_LDFILE);
}

void front_before_exit(void) {
	/* If runopts is active then restore variables else the rcfile might
	 * be flagged for saving and it'll erroneously save the previewed ones */
	if (get_active_component() & COMP_RUNOPTS_ALL)
		runopts_transit(TRANSIT_OUT);
}

/***************************************************************************
 * Clean Up Before Exit                                                    *
 ***************************************************************************/

void clean_up_before_exit(void) {
#ifndef PLATFORM_RISCOS
	int count;
#endif

	if (load_file_dialog.dirlist) free(load_file_dialog.dirlist);

	#ifdef PLATFORM_ATARI
		SDL_SetTimer (0, NULL);
	#else
		if (sdl_emulator.timer_id) SDL_RemoveTimer (sdl_emulator.timer_id);
	#endif

	/* Sound off, settings saved (emu_control.c) */
	emu_cleanup();

#ifndef PLATFORM_RISCOS
	if (control_bar.scaled) SDL_FreeSurface(control_bar.scaled);
	if (vkeyb.zx80original) SDL_FreeSurface(vkeyb.zx80original);
	if (vkeyb.zx81original) SDL_FreeSurface(vkeyb.zx81original);
	if (vkeyb.scaled) SDL_FreeSurface(vkeyb.scaled);
	if (sz81icons.original) SDL_FreeSurface(sz81icons.original);
	if (sz81icons.scaled) SDL_FreeSurface(sz81icons.scaled);
	if (zx80font.original) SDL_FreeSurface(zx80font.original);
	if (zx81font.original) SDL_FreeSurface(zx81font.original);
	if (zx82font.original) SDL_FreeSurface(zx82font.original);
	for (count = 0; count < MAX_FONTS; count++) {
		if (zx80font.scaled[count]) SDL_FreeSurface(zx80font.scaled[count]);
		if (zx81font.scaled[count]) SDL_FreeSurface(zx81font.scaled[count]);
		if (zx82font.scaled[count]) SDL_FreeSurface(zx82font.scaled[count]);
	}

	#ifdef PLATFORM_GP2X
		#if defined(TOOLCHAIN_OPEN2X) || defined(TOOLCHAIN_OPENWIZ)
			if (joystick) SDL_JoystickClose(joystick);
		#endif
	#else
		if (joystick) SDL_JoystickClose(joystick);
	#endif

	if (wm_icon) SDL_FreeSurface(wm_icon);

	#ifdef PLATFORM_ATARI
		atari_gem_exit();	/* CF-Lib's part, before SDL's appl_exit */
	#endif
	SDL_Quit();
#endif

	#ifdef __amigaos4__
		amiga_close_libs();
	#endif
}

