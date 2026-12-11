/* emu_sound.c - see emu_sound.h. audio_frame() moved here
 * from sz81's former sdl_sound.c. */

#include "sz81.h"
#include "emu_sound.h"
#include <stdint.h>

#ifdef __m68k__
#define LONG_ALIGN 1
#else
#define LONG_ALIGN 3
#endif


/***************************************************************************
 * Sound Frame                                                             *
 ***************************************************************************/
/* This function receives sound data from the emulator which we store in our
 * linear sound buffer. It is read later by the sound device */

void audio_frame(unsigned char *data, int len) {
	static int ovfcnt = 0;
	int used, over, n;

	front_sound_lock(TRUE);
	if (len >= SOUND_BUFFER_SIZE) {		/* keep the newest */
		data += len - (SOUND_BUFFER_SIZE - 1);
		len = SOUND_BUFFER_SIZE - 1;
	}
	used = (audio.buffer_end - audio.buffer_start + SOUND_BUFFER_SIZE) %
		SOUND_BUFFER_SIZE;
	over = used + len - (SOUND_BUFFER_SIZE - 1);
	if (over > 0) {				/* drop the oldest */
		audio.buffer_start = (audio.buffer_start + over) % SOUND_BUFFER_SIZE;
		if (ovfcnt++ < 10) fprintf(stderr, "%s: Sound buffer overflow\n", __func__);
	}
	n = SOUND_BUFFER_SIZE - audio.buffer_end;	/* up to the wrap */
	if (n > len) n = len;
	memcpy(audio.buffer + audio.buffer_end, data, n);
	memcpy(audio.buffer, data + n, len - n);
	audio.buffer_end = (audio.buffer_end + len) % SOUND_BUFFER_SIZE;
	front_sound_lock(FALSE);
}


void emu_sound_flush(void) {
	audio.buffer_start = audio.buffer_end = 0;
}

void emu_sound_opened(int freq) {
	extern int sound_freq;		/* sound.c */

	sound_freq = freq;
	audio.state = TRUE;
}

void emu_sound_closed(void) {
	audio.state = FALSE;
}

int emu_sound_read(unsigned char *dst, int n) {
	int used = (audio.buffer_end - audio.buffer_start + SOUND_BUFFER_SIZE) %
		SOUND_BUFFER_SIZE;
	int first;

	if (n > used) n = used;
	first = SOUND_BUFFER_SIZE - audio.buffer_start;	/* up to the wrap */
	if (first > n) first = n;
	memcpy(dst, audio.buffer + audio.buffer_start, first);
	memcpy(dst + first, audio.buffer, n - first);
	audio.buffer_start = (audio.buffer_start + n) % SOUND_BUFFER_SIZE;
	return n;
}

void emu_sound_convert(const unsigned char *src, long frames, int srcch,
	void *dst, int bits, int issigned, int dstch, int swap) {
	unsigned char *d8 = dst;
	unsigned short *d16 = dst;
	long i;
	int c;

	/* The common case, 8 bit signed as it comes: four bytes at a time (a
	 * 68000 wants even addresses, others multiples of four) */
	if (bits == 8 && issigned && srcch == dstch &&
		!(((uintptr_t)src | (uintptr_t)dst) & LONG_ALIGN)) {
		const uint32_t *s32 = (const uint32_t *)src;
		uint32_t *d32 = dst;
		long n = frames * srcch, longs = n >> 2;

		for (i = 0; i < longs; i++)
			*d32++ = *s32++ ^ 0x80808080UL;
		for (i = longs * 4; i < n; i++)
			d8[i] = src[i] ^ 0x80;
		return;
	}

	for (i = 0; i < frames; i++, src += srcch) {
		for (c = 0; c < dstch; c++) {
			/* stereo into mono: the mean of the two */
			int s = srcch == 2 && dstch == 1 ? (src[0] + src[1]) >> 1 :
				src[srcch == 2 ? c : 0];

			if (bits == 8) {
				*d8++ = issigned ? s ^ 0x80 : s;
			} else {
				unsigned v = (unsigned)(issigned ? s ^ 0x80 : s) << 8;

				*d16++ = swap ? v >> 8 : v;
			}
		}
	}
}
