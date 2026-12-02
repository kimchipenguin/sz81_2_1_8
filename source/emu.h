/* emu.h - the emulator without its front end (emu_*.c), and what it needs
 * from a front end */
#ifndef EMU_H
#define EMU_H

/* emu_control.c */
void emu_defaults(void);
void emu_settings_monitor(void);
void emu_cleanup(void);

/* emu_keys.c */
void emu_remaps_init(int have_joystick, const char *joystick_name);
void emu_matrix_update(void);

/* The front end provides these, and get_active_component(),
 * notification_show(), check_events(), update_scrn(), sdl_sound_*() */
void front_model_changed(void);	/* ZX80/ZX81 switched, before the reset */
void front_before_exit(void);

#endif
