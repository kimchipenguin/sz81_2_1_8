/* emu_sound.h - the buffer between the emulator's sound and the device, and
 * the conversion to a device's sample format */
#ifndef EMU_SOUND_H
#define EMU_SOUND_H

/* Takes up to n bytes of what sdl_sound_frame() was given (unsigned 8 bit,
 * as sz81 makes it). On exit: returns the number taken */
int emu_sound_read(unsigned char *dst, int n);

/* frames sample frames of unsigned 8 bit with srcch channels (1 or 2) into
 * dst with dstch channels and bits (8 or 16) per sample; issigned and swap
 * (16 bit: low byte first, on a big-endian machine) as the device wants */
void emu_sound_convert(const unsigned char *src, long frames, int srcch,
	void *dst, int bits, int issigned, int dstch, int swap);

/* Empties the buffer */
void emu_sound_flush(void);
/* A device opened at freq samples a second (which the emulator then makes
 * its sound at), or was closed */
void emu_sound_opened(int freq);
void emu_sound_closed(void);

/* The device's side: keep a callback out while the buffer changes */
void front_sound_lock(int on);

/* The device the emulator uses: sdl_sound.c or atari_sound.c. On exit:
 * sdl_sound_init() returns FALSE on success else TRUE */
int sdl_sound_init(int freq, int *stereo, int *sixteenbit);
void sdl_sound_end(void);

/* atari_sound.c: fill what the DMA has played; silence, before something
 * that stops the polls */
void atari_sound_poll(void);
void atari_sound_hush(void);

#endif
