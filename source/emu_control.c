/* emu_control.c - running the emulator: default settings, the command line,
 * acting on changed settings, frame timing, pause, hold, reset and exit.
 * No SDL calls; what only the front end can do is a hook (emu.h). Moved
 * here from sdl_engine.c and sdl_input.c. */

#include "sdl_engine.h"
#include "emu.h"

extern int zx80, ramsize;

int sdl_emulator_ramsize = 16;      // Here so can handle save state
int sdl_emulator_model = MODEL_ZX81;

/***************************************************************************
 * Default Settings                                                        *
 ***************************************************************************/
/* Everything that a command line option or the rcfile may override */

void emu_defaults(void) {
	joystick_dead_zone = JOYSTICK_DEAD_ZONE;
	sdl_key_repeat.delay = KEY_REPEAT_DELAY;
	sdl_key_repeat.interval = KEY_REPEAT_INTERVAL;
	sdl_emulator.model = &zx80;		/* It's a lot easier to do this */
	sdl_emulator.m1not = 0;
#ifdef UDG_CHAR16
	sdl_emulator.wrx = HIRESDISABLED;
	sdl_emulator.chrgen = CHRGENCHR16;
#else
	sdl_emulator.wrx = HIRESWRX;
	sdl_emulator.chrgen = CHRGENSINCLAIR;
#endif
	sdl_emulator.frameskip = 0;		/* Make no skip the default */
	sdl_emulator.ramsize = 16;		/* 16K is the default */
	sdl_emulator.invert = 0;		/* Off is the default */
	#if defined(PLATFORM_GP2X)
		sdl_sound.volume = 30;
	#elif defined(PLATFORM_RISCOS)
		sdl_sound.volume = 20;
	#else
		sdl_sound.volume = 128;
	#endif
	sdl_sound.device = DEVICE_NONE;
	sdl_sound.stereo = FALSE;
	vkeyb.alpha = SDL_ALPHA_OPAQUE;
	vkeyb.autohide = FALSE;
	vkeyb.toggle_shift = FALSE;
	colours.colour_key = 0xff0080;
	colours.bmf_fg_default = 0xffffff;
	colours.emu_fg = 0x202018;
	colours.emu_bg = 0xf0f0e8;
	colours.hs_load_selected = 0x00ff00;
	colours.hs_load_pressed = 0xffc000;
	colours.hs_vkeyb_zx80_selected = 0x00ff00;
	colours.hs_vkeyb_zx80_pressed = 0xffff00;
	colours.hs_vkeyb_zx80_toggle_pressed = 0xff4000;
	colours.hs_vkeyb_zx81_selected = 0x00ff00;
	colours.hs_vkeyb_zx81_pressed = 0xffc000;
	colours.hs_vkeyb_zx81_toggle_pressed = 0xff4000;
	colours.hs_ctb_selected = 0x00ff00;
	colours.hs_ctb_pressed = 0xffc000;
	colours.hs_options_selected = 0x00ff00;
	colours.hs_options_pressed = 0xffc000;
	sdl_com_line.fullscreen = UNDEFINED;
	sdl_com_line.scale = UNDEFINED;
	sdl_com_line.xres = UNDEFINED;
	sdl_com_line.yres = UNDEFINED;
	sdl_com_line.filename[0] = 0;

	sdl_emulator.state = TRUE;
	sdl_emulator.speed = 20;		/* 1000ms/50Hz=20ms is the default */
	sdl_emulator.autoload = FALSE;
	sdl_emulator.paused = FALSE;
	sdl_sound.state = FALSE;
	rcfile.rewrite = FALSE;
	sdl_zx80rom.state = FALSE;
	sdl_zx81rom.state = FALSE;
	show_input_id = FALSE;
	strcpy(startdir, ""); getcwd(startdir, 256); startdir[255] = 0;
	strcpy(load_file_dialog.dir, startdir);
	strcpy(load_file_dialog.loaded, "");
	load_file_dialog.method = LOAD_FILE_METHOD_NONE;
}

/***************************************************************************
 * Process the Command Line Options                                        *
 ***************************************************************************/
/* On exit: returns TRUE on error
 *          else FALSE */

int sdl_com_line_process(int argc, char *argv[]) {
	int count;

#ifdef __amigaos4__
	if(argc == 0) amiga_read_tooltypes((struct WBStartup *)argv);
#endif

	if (argc > 1) {
		for (count = 1; count < argc; count++) {
			if (!strcmp (argv[count], "-f")) {
				sdl_com_line.fullscreen = TRUE;
			} else if (!strcmp (argv[count], "-w")) {
				sdl_com_line.fullscreen = FALSE;
			} else if (!strcmp (argv[count], "-n")) {
				useNTSC = true;
			} else if (!strcmp (argv[count], "-c")) {
				centreScreen = false;
			} else if (!strcmp (argv[count], "-p")) {
				fiveSevenSix = true;
			} else if (!strcmp (argv[count], "-b")) {
				fullDisplay = true;
			} else if (!strcmp (argv[count], "-l")) {
				romLoad = true;
			} else if (!strcmp (argv[count], "-s")) {
				romSave = true;
			} else if (sscanf (argv[count], "-v%i",
			    &vertTol) == 1 ) {
				if ((vertTol > 150) || (vertTol < 1)) {
					fprintf(stdout, "Invalid vertical tolerance. Allowed range 1 to 150.\n");
					return TRUE;
				}
			} else if (sscanf (argv[count], "-%ix%i", 
				&sdl_com_line.xres, &sdl_com_line.yres) == 2) {
				if (!(((sdl_com_line.yres == DISPLAY_N_HEIGHT) && (sdl_com_line.xres == DISPLAY_N_WIDTH)) ||
				      ((sdl_com_line.yres == DISPLAY_N_HEIGHT * 2) && (sdl_com_line.xres == DISPLAY_N_WIDTH * 2)) ||
					  ((sdl_com_line.yres == DISPLAY_N_HEIGHT * 3) && (sdl_com_line.xres == DISPLAY_N_WIDTH * 3)))) {
					fprintf (stdout, "Invalid resolution: %ix%i, %ix%i and %ix%i supported.\n",
					         DISPLAY_N_WIDTH, DISPLAY_N_HEIGHT,
					         DISPLAY_N_WIDTH * 2, DISPLAY_N_HEIGHT * 2,
					         DISPLAY_N_WIDTH * 3, DISPLAY_N_HEIGHT * 3);
					return TRUE;
				}
			} else if (sdl_filetype_casecmp(argv[count], ".o") == 0 ||
				sdl_filetype_casecmp(argv[count], ".80") == 0 ||
				sdl_filetype_casecmp(argv[count], ".p") == 0 ||
				sdl_filetype_casecmp(argv[count], ".81") == 0 ||
				sdl_filetype_casecmp(argv[count], ".p81") == 0) {
				strcpy(sdl_com_line.filename, argv[count]);
			} else {
				/*   1234567890123456789012345678901234567890 <- Formatting for small terminal. */
				fprintf (stdout,
					"z81 2.1 - copyright (C) 1994-2004 Ian Collier and Russell Marks.\n"
					"sz81 " VERSION " (unofficial, see NEWS) - copyright (C) 2007-2011 Thunor and Chris Young.\n\n"
					"usage: sz81 [-fhwpbncls] [-vTOL] [-XRESxYRES] [filename.{o|p|80|81|p81}]\n\n"
					"  -f  run the program fullscreen\n"
					"  -h  this usage help\n"
					"  -w  run the program in a window\n"
					"  -p  576 line display (360 pixels by 288)\n"
					"  -b  full display (414 pixels by 313)\n"
					"  -n  Emulate NTSC ZX81\n"
					"  -c  Do not centre screen in display window\n"
					"  -l  Emulate real time load speeds\n"
					"  -s  Emulate real time save speeds\n"
					"  -vTOL      e.g. -v100 for 100 line vertical sync tolerance\n"
					"  -XRESxYRES e.g. -800x480\n\n");
				return TRUE;
			}
		}
	}

	/* Process sz81's command line options */
	if (sdl_com_line.fullscreen != UNDEFINED && sdl_com_line.fullscreen)
		video.fullscreen = SDL_FULLSCREEN;
	if (sdl_com_line.xres != UNDEFINED) {
		/* Calculate the scale for the requested resolution */
		if (sdl_com_line.xres / 240 > sdl_com_line.yres / 240) {
			sdl_com_line.scale = sdl_com_line.yres / 240;
		} else {
			sdl_com_line.scale = sdl_com_line.xres / 240;
		}
		video.scale = sdl_com_line.scale;
		video.xres = sdl_com_line.xres;
		video.yres = sdl_com_line.yres;
	}

	if (fullDisplay)
	{
		centreScreen = false;
		video.xres = DISPLAY_F_WIDTH * video.scale;
		video.yres = DISPLAY_F_HEIGHT * video.scale;
		fiveSevenSix = false;
	}

	if (fiveSevenSix)
	{
		centreScreen = false;
		video.xres = DISPLAY_P_WIDTH * video.scale;
		video.yres = DISPLAY_P_HEIGHT * video.scale;
	}
	if (*sdl_com_line.filename) {
		/* sdl_load_file will detect this preset method when
		 * autoloading is triggered at the top of z80.c */
		load_file_dialog.method = LOAD_FILE_METHOD_AUTOLOAD;
		sdl_emulator.autoload = TRUE;
	}

	#ifdef SDL_DEBUG_COM_LINE
		printf("%s:\n", __func__);
		printf("  argc=%i\n", argc);
		for (count = 0; count < argc; count++) {
			printf("  %i: %s\n", count, argv[count]);
		}
		printf("  sdl_com_line.fullscreen=%i\n", sdl_com_line.fullscreen);
		printf("  sdl_com_line.scale=%i\n", sdl_com_line.scale);
		printf("  sdl_com_line.xres=%i\n", sdl_com_line.xres);
		printf("  sdl_com_line.yres=%i\n", sdl_com_line.yres);
		printf("  sdl_com_line.filename=%s\n", sdl_com_line.filename);
	#endif

	return FALSE;
}

/***************************************************************************
 * Settings Monitor                                                        *
 ***************************************************************************/
/* Called by the front end's component executive every frame: takes changed
 * machine settings, resetting the emulated machine where needed */

void emu_settings_monitor(void) {
	static int sdl_emulator_m1not = FALSE;
	static int sdl_emulator_wrx = HIRESWRX;
	static int sdl_emulator_chrgen = CHRGENSINCLAIR;
	#ifdef OSS_SOUND_SUPPORT
		static int sdl_sound_device = 0;
		static int sdl_sound_stereo = 0;
	#endif

	/* Monitor machine model changes i.e. ZX80/ZX81 switching */
	if (sdl_emulator_model != *sdl_emulator.model) {
		sdl_emulator_model = *sdl_emulator.model;
		/* The front end: keyboard picture, file list, ... */
		front_model_changed();
		/* Reset the emulator */
		emulator_reset();
	}

	/* Monitor RAM size changes */
	if (sdl_emulator_ramsize != sdl_emulator.ramsize) {
		sdl_emulator_ramsize = sdl_emulator.ramsize;
		/* Reset the emulator */
		emulator_reset();
	}
	/* Monitor M1NOT changes */
	if (sdl_emulator_m1not != sdl_emulator.m1not) {
		sdl_emulator_m1not = sdl_emulator.m1not;
		/* Reset the emulator */
		emulator_reset();
	}

	/* Monitor WRX changes */
	if (sdl_emulator_wrx != sdl_emulator.wrx) {
		sdl_emulator_wrx = sdl_emulator.wrx;
		useWRX = (sdl_emulator_wrx != 0);
	}

	/* Monitor character generator changes */
	if (sdl_emulator_chrgen != sdl_emulator.chrgen) {
		sdl_emulator_chrgen = sdl_emulator.chrgen;
		useQSUDG = (sdl_emulator_chrgen == CHRGENQS);
		chr128 = (sdl_emulator_chrgen == CHRGENCHR16);
	}

	#ifdef OSS_SOUND_SUPPORT
		/* Monitor sound device and stereo changes */
		if (sdl_sound_device != sdl_sound.device || sdl_sound_stereo != sdl_sound.stereo) {
			/* Update stereo regardless */
			sdl_sound_stereo = sdl_sound.stereo;
			/* Only restart the mainloop if either the sound device 
			 * has changed or stereo has changed for an AY device */
			if (sdl_sound_device != sdl_sound.device ||
				(sdl_sound_device == DEVICE_QUICKSILVA || sdl_sound_device == DEVICE_ZONX)) {
				sdl_sound_device = sdl_sound.device;
				switch (sdl_sound.device) {
					case DEVICE_NONE:
						sound = 0; sound_ay = 0; sound_vsync = 0;
						sound_ay_type = DEVICE_NONE;
						sound_stereo = sound_stereo_acb = 0;
						break;
					case DEVICE_QUICKSILVA:
						sound = 1; sound_ay = 1; sound_vsync = 0;
						sound_ay_type = DEVICE_QUICKSILVA;
						if (sdl_sound.stereo) {
							sound_stereo = sound_stereo_acb = 1;
						} else {
							sound_stereo = sound_stereo_acb = 0;
						}
						break;
					case DEVICE_ZONX:
						sound = 1; sound_ay = 1; sound_vsync = 0;
						sound_ay_type = DEVICE_ZONX;
						if (sdl_sound.stereo) {
							sound_stereo = sound_stereo_acb = 1;
						} else {
							sound_stereo = sound_stereo_acb = 0;
						}
						break;
					case DEVICE_VSYNC:
						sound = 1; sound_ay = 0; sound_vsync = 1;
						sound_ay_type = DEVICE_NONE;
						sound_stereo = sound_stereo_acb = 0;
						break;
				}
				/* Reset the emulator */
				emulator_reset();
			}
		}
	#endif
}

/***************************************************************************
 * Emulator Timer                                                          *
 ***************************************************************************/

Uint32 emulator_timer(Uint32 interval, void *param) {
	static int intervals = 0;

	intervals++;
	if (intervals >= sdl_emulator.speed / 10) {
		signal_int_flag = TRUE;
		intervals = 0;
	}
	
	return interval;
}

/***************************************************************************
 * Toggle Emulator Paused                                                  *
 ***************************************************************************/
/* This is called from multiple places.
 *
 * On entry: int force = TRUE to force a toggle when called by the engine
 *                       and the currently active component doesn't match */

void toggle_emulator_paused(int force) {

	if ((get_active_component() == COMP_VKEYB ||
		get_active_component() == COMP_CTB ||
		get_active_component() == COMP_EMU) ||
		force) {
		if (!sdl_emulator.paused) {
			sdl_emulator.paused = TRUE;
			emulator_hold(&sdl_emulator.paused);
		} else {
			sdl_emulator.paused = FALSE;
		}
	}
}

/***************************************************************************
 * Emulator Reset                                                          *
 ***************************************************************************/
/* The mainloop is restarted via this function */

void emulator_reset(void) {

	/* Erase record of which program was last loaded/saved */
	strcpy(load_file_dialog.loaded, "");

	/* If the user paused the emulator then unpause it */
	if (sdl_emulator.paused) toggle_emulator_paused(TRUE);

	/* Restart mainloop on return */
	interrupted = INTERRUPT_EMULATOR_RESET;
}

/***************************************************************************
 * Emulator Hold                                                           *
 ***************************************************************************/
/* This will place the emulator into a holding position until the condition
 * changes or the user has initiated emulator exit.
 * 
 * On entry: int *condition points to the variable to monitor
 *  On exit: returns TRUE if emulator exit detected
 *           else FALSE */

int emulator_hold(int *condition) {
	int origcond = *condition;
	int retval = FALSE;

	do {
		/* This waits until it's time to process the next frame
		 * (signal_int_flag=1) */
		frame_pause();
		/* This calls update_scrn if the frame is to be rendered
		 * i.e. not skipped, calls check_events which then calls
		 * keyboard_update */
		do_interrupt();
		/* If the user initiates emulator exit then quit loop */
		if (interrupted == INTERRUPT_EMULATOR_EXIT) retval = TRUE;
	} while (origcond == *condition && !retval);

	return retval;
}

/***************************************************************************
 * Timer Poll                                                              *
 ***************************************************************************/
/* Without an alarm of SDL's: the front end calls this while it waits, and
 * emulator_timer() gets the 10ms intervals that have passed */

void emu_timer_poll(unsigned long ms) {
	static unsigned long last;
	static int started;
	int n;

	if (!started) {
		started = TRUE;
		last = ms;
	}
	for (n = 0; ms - last >= 10; n++) {
		if (n == 10) {		/* far behind: drop the rest */
			last = ms;
			break;
		}
		last += 10;
		emulator_timer(10, NULL);
	}
}

/***************************************************************************
 * Emulator Exit                                                           *
 ***************************************************************************/
/* The settings are saved without asking, by emu_cleanup() */

void emulator_exit(void) {
	front_before_exit();

	/* Exit mainloop on return */
	interrupted = INTERRUPT_EMULATOR_EXIT;
}

/***************************************************************************
 * Clean Up                                                                *
 ***************************************************************************/
/* The emulator's part of the exit */

void emu_cleanup(void) {
	#ifdef OSS_SOUND_SUPPORT
		sdl_sound_end();
	#endif

	if (rcfile.rewrite) rcfile_write();
}
