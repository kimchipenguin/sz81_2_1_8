/* emu_control.c - running the emulator: default settings, the command line,
 * acting on changed settings, frame timing, pause, hold, reset and exit.
 * No SDL calls; what only the front end can do is a hook (emu.h). Moved
 * here from sdl_engine.c and sdl_input.c. */

#include "sz81.h"
#include "emu.h"

extern int zx80, ramsize;

int emulator_ramsize = 16;      // Here so can handle save state
int emulator_model = MODEL_ZX81;

/***************************************************************************
 * Default Settings                                                        *
 ***************************************************************************/
/* Everything that a command line option or the rcfile may override */

void emu_defaults(void) {
	joystick_dead_zone = JOYSTICK_DEAD_ZONE;
	key_repeat.delay = KEY_REPEAT_DELAY;
	key_repeat.interval = KEY_REPEAT_INTERVAL;
	emulator.model = &zx80;		/* It's a lot easier to do this */
	emulator.m1not = 0;
#ifdef UDG_CHAR16
	emulator.wrx = HIRESDISABLED;
	emulator.chrgen = CHRGENCHR16;
#else
	emulator.wrx = HIRESWRX;
	emulator.chrgen = CHRGENSINCLAIR;
#endif
	emulator.frameskip = 0;		/* Make no skip the default */
	emulator.ramsize = 16;		/* 16K is the default */
	emulator.invert = 0;		/* Off is the default */
		audio.volume = 128;
	audio.device = DEVICE_NONE;
	audio.stereo = FALSE;
	vkeyb.alpha = ALPHA_OPAQUE;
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
	com_line.fullscreen = UNDEFINED;
	com_line.scale = UNDEFINED;
	com_line.xres = UNDEFINED;
	com_line.yres = UNDEFINED;
	com_line.filename[0] = 0;

	emulator.state = TRUE;
	emulator.speed = 20;		/* 1000ms/50Hz=20ms is the default */
	emulator.autoload = FALSE;
	emulator.paused = FALSE;
	audio.state = FALSE;
	rcfile.rewrite = FALSE;
	zx80rom.state = FALSE;
	zx81rom.state = FALSE;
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

int com_line_process(int argc, char *argv[]) {
	int count;


	if (argc > 1) {
		for (count = 1; count < argc; count++) {
			if (!strcmp (argv[count], "-f")) {
				com_line.fullscreen = TRUE;
			} else if (!strcmp (argv[count], "-w")) {
				com_line.fullscreen = FALSE;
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
				&com_line.xres, &com_line.yres) == 2) {
				if (!(((com_line.yres == DISPLAY_N_HEIGHT) && (com_line.xres == DISPLAY_N_WIDTH)) ||
				      ((com_line.yres == DISPLAY_N_HEIGHT * 2) && (com_line.xres == DISPLAY_N_WIDTH * 2)) ||
					  ((com_line.yres == DISPLAY_N_HEIGHT * 3) && (com_line.xres == DISPLAY_N_WIDTH * 3)))) {
					fprintf (stdout, "Invalid resolution: %ix%i, %ix%i and %ix%i supported.\n",
					         DISPLAY_N_WIDTH, DISPLAY_N_HEIGHT,
					         DISPLAY_N_WIDTH * 2, DISPLAY_N_HEIGHT * 2,
					         DISPLAY_N_WIDTH * 3, DISPLAY_N_HEIGHT * 3);
					return TRUE;
				}
			} else if (filetype_casecmp(argv[count], ".o") == 0 ||
				filetype_casecmp(argv[count], ".80") == 0 ||
				filetype_casecmp(argv[count], ".p") == 0 ||
				filetype_casecmp(argv[count], ".81") == 0 ||
				filetype_casecmp(argv[count], ".p81") == 0) {
				strcpy(com_line.filename, argv[count]);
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
	if (com_line.fullscreen != UNDEFINED && com_line.fullscreen)
		video.fullscreen = VIDEO_FULLSCREEN;
	if (com_line.xres != UNDEFINED) {
		/* Calculate the scale for the requested resolution */
		if (com_line.xres / 240 > com_line.yres / 240) {
			com_line.scale = com_line.yres / 240;
		} else {
			com_line.scale = com_line.xres / 240;
		}
		video.scale = com_line.scale;
		video.xres = com_line.xres;
		video.yres = com_line.yres;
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
	if (*com_line.filename) {
		/* load_file will detect this preset method when
		 * autoloading is triggered at the top of z80.c */
		load_file_dialog.method = LOAD_FILE_METHOD_AUTOLOAD;
		emulator.autoload = TRUE;
	}


	return FALSE;
}

/***************************************************************************
 * Settings Monitor                                                        *
 ***************************************************************************/
/* Called by the front end's component executive every frame: takes changed
 * machine settings, resetting the emulated machine where needed */

void emu_settings_monitor(void) {
	static int last_m1not = FALSE;
	static int last_wrx = HIRESWRX;
	static int last_chrgen = CHRGENSINCLAIR;
		static int audio_device_was = 0;
		static int audio_stereo_was = 0;

	/* Monitor machine model changes i.e. ZX80/ZX81 switching */
	if (emulator_model != *emulator.model) {
		emulator_model = *emulator.model;
		/* The front end: keyboard picture, file list, ... */
		front_model_changed();
		/* Reset the emulator */
		emulator_reset();
	}

	/* Monitor RAM size changes */
	if (emulator_ramsize != emulator.ramsize) {
		emulator_ramsize = emulator.ramsize;
		/* Reset the emulator */
		emulator_reset();
	}
	/* Monitor M1NOT changes */
	if (last_m1not != emulator.m1not) {
		last_m1not = emulator.m1not;
		/* Reset the emulator */
		emulator_reset();
	}

	/* Monitor WRX changes */
	if (last_wrx != emulator.wrx) {
		last_wrx = emulator.wrx;
		useWRX = (last_wrx != 0);
	}

	/* Monitor character generator changes */
	if (last_chrgen != emulator.chrgen) {
		last_chrgen = emulator.chrgen;
		useQSUDG = (last_chrgen == CHRGENQS);
		chr128 = (last_chrgen == CHRGENCHR16);
	}

		/* Monitor sound device and stereo changes */
		if (audio_device_was != audio.device || audio_stereo_was != audio.stereo) {
			/* Update stereo regardless */
			audio_stereo_was = audio.stereo;
			/* Only restart the mainloop if either the sound device 
			 * has changed or stereo has changed for an AY device */
			if (audio_device_was != audio.device ||
				(audio_device_was == DEVICE_QUICKSILVA || audio_device_was == DEVICE_ZONX)) {
				audio_device_was = audio.device;
				switch (audio.device) {
					case DEVICE_NONE:
						sound = 0; sound_ay = 0; sound_vsync = 0;
						sound_ay_type = DEVICE_NONE;
						sound_stereo = sound_stereo_acb = 0;
						break;
					case DEVICE_QUICKSILVA:
						sound = 1; sound_ay = 1; sound_vsync = 0;
						sound_ay_type = DEVICE_QUICKSILVA;
						if (audio.stereo) {
							sound_stereo = sound_stereo_acb = 1;
						} else {
							sound_stereo = sound_stereo_acb = 0;
						}
						break;
					case DEVICE_ZONX:
						sound = 1; sound_ay = 1; sound_vsync = 0;
						sound_ay_type = DEVICE_ZONX;
						if (audio.stereo) {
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
}

/***************************************************************************
 * Emulator Timer                                                          *
 ***************************************************************************/

uint32_t emulator_timer(uint32_t interval, void *param) {
	static int intervals = 0;

	intervals++;
	if (intervals >= emulator.speed / 10) {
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
		if (!emulator.paused) {
			emulator.paused = TRUE;
			emulator_hold(&emulator.paused);
		} else {
			emulator.paused = FALSE;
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
	if (emulator.paused) toggle_emulator_paused(TRUE);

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
/* Without a timer interrupt: the front end calls this while it waits, and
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
		audio_end();

	if (rcfile.rewrite) rcfile_write();
}
