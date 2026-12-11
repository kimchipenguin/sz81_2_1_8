/* emu_keys.c - the keyboard of the emulated machine: the buffer of pressed
 * keys (indexed by SDL 1.2 key codes), the default control remappings and
 * the ZX keyboard matrix made from the buffer. No SDL calls, no UI. Moved
 * here from sdl_input.c and sdl_main.c. */

#include "sz81.h"
#include "emu.h"

/***************************************************************************
 * Default Control Remappings                                              *
 ***************************************************************************/
/* Erases the keyboard buffer and sets up the control remappings; the
 * joystick ones only when there is one. Only called once */

void emu_remaps_init(int have_joystick, const char *joystick_name) {
	int count, index;

	/* Erase the keyboard buffer */
	for (count = 0; count < MAX_KEYCODES; count++)
		keyboard_buffer[count] = EV_RELEASED;
	
	/* Undefine all the control remappings */
	for (count = 0; count < MAX_CTRL_REMAPS; count++) {
		ctrl_remaps[count].components = UNDEFINED;
		ctrl_remaps[count].protected = UNDEFINED;
		ctrl_remaps[count].device = UNDEFINED;
		ctrl_remaps[count].id = UNDEFINED;
		ctrl_remaps[count].remap_device = UNDEFINED;
		ctrl_remaps[count].remap_id = UNDEFINED;
		ctrl_remaps[count].remap_mod_id = UNDEFINED;
	}

	/* Set some default controls for platform */
	index = -1;
	/* Keyboard to keyboard */
	/* Universally active */
	ctrl_remaps[++index].components = COMP_ALL;
	ctrl_remaps[index].protected = TRUE;
	ctrl_remaps[index].device = DEVICE_KEYBOARD;
	ctrl_remaps[index].id = KEY_RSHIFT;
	ctrl_remaps[index].remap_device = DEVICE_KEYBOARD;
	ctrl_remaps[index].remap_id = KEY_LSHIFT;

	/* Active within emulator/vkeyb/ctb */
	ctrl_remaps[++index].components = COMP_EMU | COMP_VKEYB;
	ctrl_remaps[index].protected = TRUE;
	ctrl_remaps[index].device = DEVICE_KEYBOARD;
	ctrl_remaps[index].id = KEY_UP;
	ctrl_remaps[index].remap_device = DEVICE_KEYBOARD;
	ctrl_remaps[index].remap_id = KEY_7;
	ctrl_remaps[index].remap_mod_id = KEY_LSHIFT;

	ctrl_remaps[++index].components = COMP_EMU | COMP_VKEYB;
	ctrl_remaps[index].protected = TRUE;
	ctrl_remaps[index].device = DEVICE_KEYBOARD;
	ctrl_remaps[index].id = KEY_DOWN;
	ctrl_remaps[index].remap_device = DEVICE_KEYBOARD;
	ctrl_remaps[index].remap_id = KEY_6;
	ctrl_remaps[index].remap_mod_id = KEY_LSHIFT;

	ctrl_remaps[++index].components = COMP_EMU | COMP_VKEYB;
	ctrl_remaps[index].protected = TRUE;
	ctrl_remaps[index].device = DEVICE_KEYBOARD;
	ctrl_remaps[index].id = KEY_LEFT;
	ctrl_remaps[index].remap_device = DEVICE_KEYBOARD;
	ctrl_remaps[index].remap_id = KEY_5;
	ctrl_remaps[index].remap_mod_id = KEY_LSHIFT;

	ctrl_remaps[++index].components = COMP_EMU | COMP_VKEYB;
	ctrl_remaps[index].protected = TRUE;
	ctrl_remaps[index].device = DEVICE_KEYBOARD;
	ctrl_remaps[index].id = KEY_RIGHT;
	ctrl_remaps[index].remap_device = DEVICE_KEYBOARD;
	ctrl_remaps[index].remap_id = KEY_8;
	ctrl_remaps[index].remap_mod_id = KEY_LSHIFT;

	ctrl_remaps[++index].components = COMP_EMU | COMP_VKEYB;
	ctrl_remaps[index].protected = TRUE;
	ctrl_remaps[index].device = DEVICE_KEYBOARD;
	ctrl_remaps[index].id = KEY_BACKSPACE;
	ctrl_remaps[index].remap_device = DEVICE_KEYBOARD;
	ctrl_remaps[index].remap_id = KEY_0;
	ctrl_remaps[index].remap_mod_id = KEY_LSHIFT;

	ctrl_remaps[++index].components = COMP_EMU | COMP_VKEYB;
	ctrl_remaps[index].protected = TRUE;
	ctrl_remaps[index].device = DEVICE_KEYBOARD;
	ctrl_remaps[index].id = KEY_COMMA;
	ctrl_remaps[index].remap_device = DEVICE_KEYBOARD;
	ctrl_remaps[index].remap_id = KEY_PERIOD;
	ctrl_remaps[index].remap_mod_id = KEY_LSHIFT;

	/* Active within the load selector only */
	ctrl_remaps[++index].components = COMP_LOAD;
	ctrl_remaps[index].protected = TRUE;
	ctrl_remaps[index].device = DEVICE_KEYBOARD;
	ctrl_remaps[index].id = KEY_PAGEUP;
	ctrl_remaps[index].remap_device = DEVICE_KEYBOARD;
	ctrl_remaps[index].remap_id = KEY_q;
	ctrl_remaps[index].remap_mod_id = KEY_LSHIFT;

	ctrl_remaps[++index].components = COMP_LOAD;
	ctrl_remaps[index].protected = TRUE;
	ctrl_remaps[index].device = DEVICE_KEYBOARD;
	ctrl_remaps[index].id = KEY_PAGEDOWN;
	ctrl_remaps[index].remap_device = DEVICE_KEYBOARD;
	ctrl_remaps[index].remap_id = KEY_a;
	ctrl_remaps[index].remap_mod_id = KEY_LSHIFT;

	/* Active within dialog/ldfile/sstate/runopts */
	ctrl_remaps[++index].components = COMP_DIALOG | COMP_LDFILE | COMP_SSTATE | COMP_RUNOPTS_ALL;
	ctrl_remaps[index].protected = TRUE;
	ctrl_remaps[index].device = DEVICE_KEYBOARD;
	ctrl_remaps[index].id = KEY_LEFT;
	ctrl_remaps[index].remap_device = DEVICE_CURSOR;
	ctrl_remaps[index].remap_id = CURSOR_W;

	ctrl_remaps[++index].components = COMP_DIALOG | COMP_LDFILE | COMP_SSTATE | COMP_RUNOPTS_ALL;
	ctrl_remaps[index].protected = TRUE;
	ctrl_remaps[index].device = DEVICE_KEYBOARD;
	ctrl_remaps[index].id = KEY_RIGHT;
	ctrl_remaps[index].remap_device = DEVICE_CURSOR;
	ctrl_remaps[index].remap_id = CURSOR_E;

	ctrl_remaps[++index].components = COMP_DIALOG | COMP_LDFILE | COMP_SSTATE | COMP_RUNOPTS_ALL;
	ctrl_remaps[index].protected = TRUE;
	ctrl_remaps[index].device = DEVICE_KEYBOARD;
	ctrl_remaps[index].id = KEY_RETURN;
	ctrl_remaps[index].remap_device = DEVICE_CURSOR;
	ctrl_remaps[index].remap_id = CURSOR_HIT;

	/* Active within sstate/runopts */
	ctrl_remaps[++index].components = COMP_SSTATE | COMP_RUNOPTS_ALL;
	ctrl_remaps[index].protected = TRUE;
	ctrl_remaps[index].device = DEVICE_KEYBOARD;
	ctrl_remaps[index].id = KEY_UP;
	ctrl_remaps[index].remap_device = DEVICE_CURSOR;
	ctrl_remaps[index].remap_id = CURSOR_N;

	ctrl_remaps[++index].components = COMP_SSTATE | COMP_RUNOPTS_ALL;
	ctrl_remaps[index].protected = TRUE;
	ctrl_remaps[index].device = DEVICE_KEYBOARD;
	ctrl_remaps[index].id = KEY_DOWN;
	ctrl_remaps[index].remap_device = DEVICE_CURSOR;
	ctrl_remaps[index].remap_id = CURSOR_S;

	/* Joystick to some other device.
	 * Platform specific joysticks can be hardcoded with some defaults
	 * here but otherwise their configurations should be entirely read
	 * in from the rcfile since their button/axis layouts are unknown */
	if (have_joystick) {
	}

}

/***************************************************************************
 * Keyboard Buffer Reset                                                   *
 ***************************************************************************/
/* This unpresses any pressed controls within the keyboard buffer.
 * It's used when changing the states of program components to make sure
 * that any controls that the user still has pressed don't remain unreleased
 * which can happen if the controls are component specific.
 * 
 * Resetting SHIFT is optional and is not required under normal operation.
 * 
 * On entry: shift_reset = TRUE to additionally reset SHIFT
 *           exclude1 and/or exclude2 can be used to exclude controls */

void keyboard_buffer_reset(int shift_reset, int exclude1, int exclude2) {
	int keycode;

	for (keycode = 0; keycode < MAX_KEYCODES; keycode++) {
		if ((keycode == KEY_LSHIFT && shift_reset) ||
			(!(exclude1 && keycode == exclude1) &&
			!(exclude2 && keycode == exclude2)))
			keyboard_buffer[keycode] = EV_RELEASED;
	}
}

/***************************************************************************
 * ZX Keyboard Matrix                                                      *
 ***************************************************************************/
/* keyboard_buffer[] into keyports[], unless the emulator is off or paused */

void emu_matrix_update(void) {
	int b, y;

	/* ugly, but there's no pleasant way to do this */
	if (emulator.state && !emulator.paused) {
		for (y = 0; y < 8; y++) {	/* 8 half-rows */
			b = 0;					/* we set bits in b as appropriate */
			switch (y) {			/* below comments given in order b1->b5 */
				/* left-hand side */
				case 0:	/* sft,z,x,c,v */
					if (keyboard_buffer[KEY_LSHIFT] ||
						keyboard_buffer[KEY_RSHIFT] ||
						keyboard_buffer[KEY_LCTRL] ||
						keyboard_buffer[KEY_RCTRL])
						b |= 1;
					if (keyboard_buffer[KEY_z]) b |= 2;
					if (keyboard_buffer[KEY_x]) b |= 4;
					if (keyboard_buffer[KEY_c]) b |= 8;
					if (keyboard_buffer[KEY_v]) b |= 16;
					break;
				case 1:	/* a,s,d,f,g */
					if (keyboard_buffer[KEY_a]) b |= 1;
					if (keyboard_buffer[KEY_s]) b |= 2;
					if (keyboard_buffer[KEY_d]) b |= 4;
					if (keyboard_buffer[KEY_f]) b |= 8;
					if (keyboard_buffer[KEY_g]) b |= 16;
					break;
				case 2:	/* q,w,e,r,t */
					if (keyboard_buffer[KEY_q]) b |= 1;
					if (keyboard_buffer[KEY_w]) b |= 2;
					if (keyboard_buffer[KEY_e]) b |= 4;
					if (keyboard_buffer[KEY_r]) b |= 8;
					if (keyboard_buffer[KEY_t]) b |= 16;
					break;
				case 3:	/* 1,2,3,4,5 */
					if (keyboard_buffer[KEY_1]) b |= 1;
					if (keyboard_buffer[KEY_2]) b |= 2;
					if (keyboard_buffer[KEY_3]) b |= 4;
					if (keyboard_buffer[KEY_4]) b |= 8;
					if (keyboard_buffer[KEY_5]) b |= 16;
					break;
				/* right-hand side */
				case 4:	/* 0,9,8,7,6 */
					if (keyboard_buffer[KEY_0]) b |= 1;
					if (keyboard_buffer[KEY_9]) b |= 2;
					if (keyboard_buffer[KEY_8]) b |= 4;
					if (keyboard_buffer[KEY_7]) b |= 8;
					if (keyboard_buffer[KEY_6]) b |= 16;
					break;
				case 5:	/* p,o,i,u,y */
					if (keyboard_buffer[KEY_p]) b |= 1;
					if (keyboard_buffer[KEY_o]) b |= 2;
					if (keyboard_buffer[KEY_i]) b |= 4;
					if (keyboard_buffer[KEY_u]) b |= 8;
					if (keyboard_buffer[KEY_y]) b |= 16;
					break;
				case 6:	/* ent,l,k,j,h */
					if (keyboard_buffer[KEY_RETURN]) b |= 1;
					if (keyboard_buffer[KEY_l]) b |= 2;
					if (keyboard_buffer[KEY_k]) b |= 4;
					if (keyboard_buffer[KEY_j]) b |= 8;
					if (keyboard_buffer[KEY_h]) b |= 16;
					break;
				case 7:	/* spc,dot,m,n,b */
					if (keyboard_buffer[KEY_SPACE]) b |= 1;
					if (keyboard_buffer[KEY_PERIOD]) b |= 2;
					if (keyboard_buffer[KEY_m]) b |= 4;
					if (keyboard_buffer[KEY_n]) b |= 8;
					if (keyboard_buffer[KEY_b]) b |= 16;
					break;
			}
			/* some things need top bits to be 1 */
			keyports[y] = ((b ^ 31) | 0xe0);
		}
	}
}
