/* atari_sound.c - the emulator's sound on the Atari, without SDL: a sample
 * buffer of two halves that the DMA hardware plays round and round; the
 * half just played is filled again while the program waits or polls.
 *
 * Where the sound XBIOS exists (Falcon, ARAnyM, XBIOS emulators) it is set
 * up with usound (atari/usound, MIT); on an STE or TT without it, the 8 bit
 * DMA registers are programmed directly. The same interface as sdl_sound.c,
 * which the Mac test still uses. */

/* None of sz81's headers: usound needs the registers that z80regs.h keeps
 * for the Z80 */
#include <stdio.h>
#include <string.h>
#include "emu_sound.h"

#ifdef OSS_SOUND_SUPPORT

#include <mint/osbind.h>
#include <mint/cookie.h>
#include <mint/falcon.h>
#include "usound.h"

#define FALSE 0
#define TRUE 1

#define HALF_FRAMES 1024	/* per half, about 30 to 40 ms */

enum { SND_OFF, SND_XBIOS, SND_DMA };

static int kind = SND_OFF;
static USoundContext usound;
static unsigned char *dma_buf;		/* two halves, in ST RAM */
static long half_bytes;
static int half_frames, src_ch, dev_ch, dev_bits, dev_signed, dev_swap;
static int last_half;			/* the half the DMA was in */
static long last_fill;			/* and when, in 200 Hz ticks */
static long half_ticks;			/* how long a half plays */
static union {
	unsigned long even;		/* for the conversion's long words */
	unsigned char bytes[HALF_FRAMES * 2];
} source_buf;
#define source source_buf.bytes
static int rate;			/* the device's samples a second */

void front_sound_lock(int on) { (void)on; }	/* polled: no callback */

/* ------------------------------------------- the STE/TT DMA registers */

#ifndef __mcoldfire__
#define DMA_CTRL (*(volatile unsigned char *)0xffff8901)
#define DMA_MODE (*(volatile unsigned char *)0xffff8921)
#define DMA_REG(a) (*(volatile unsigned char *)(a))

static unsigned long dma_from, dma_to, dma_count;
static unsigned char dma_rate;

static void dma_set_address(unsigned long reg, unsigned long a) {
	DMA_REG(reg) = a >> 16;
	DMA_REG(reg + 2) = a >> 8;
	DMA_REG(reg + 4) = a;
}

static long dma_start_super(void) {
	DMA_CTRL = 0;
	dma_set_address(0xffff8903, dma_from);
	dma_set_address(0xffff890f, dma_to);
	DMA_MODE = dma_rate | (dev_ch == 1 ? 0x80 : 0);
	DMA_CTRL = 3;		/* play, repeat */
	return 0;
}

static long dma_stop_super(void) {
	DMA_CTRL = 0;
	return 0;
}

static long dma_position_super(void) {
	unsigned long a, b;

	do {		/* the counter runs while it is read */
		a = (unsigned long)DMA_REG(0xffff8909) << 16 |
			(unsigned long)DMA_REG(0xffff890b) << 8 | DMA_REG(0xffff890d);
		b = (unsigned long)DMA_REG(0xffff8909) << 16 |
			(unsigned long)DMA_REG(0xffff890b) << 8 | DMA_REG(0xffff890d);
	} while ((a ^ b) & ~0xffUL);
	dma_count = b;
	return 0;
}
#endif

/* ------------------------------------------------------------ buffers */

static void fill(int half) {
	long want = (long)half_frames * src_ch;
	int got = emu_sound_read(source, want);

	memset(source + got, 128, want - got);	/* nothing there: silence */
	emu_sound_convert(source, half_frames, src_ch, dma_buf + half * half_bytes,
		dev_bits, dev_signed, dev_ch, dev_swap);
}

static void silence(void) {
	memset(source, 128, sizeof(source_buf));
	emu_sound_convert(source, half_frames, src_ch, dma_buf, dev_bits, dev_signed, dev_ch, dev_swap);
	emu_sound_convert(source, half_frames, src_ch, dma_buf + half_bytes, dev_bits, dev_signed, dev_ch, dev_swap);
}

/* DMA hardware reads ST RAM only */
static void *st_ram(long size) {
	long p = Mxalloc(size, 0);

	if (p == -32) p = (long)Malloc(size);	/* TOS without Mxalloc */
	return p > 0 ? (void *)p : NULL;
}

static int playing_half(void) {
	long pos = 0;

	if (kind == SND_XBIOS) {
		long ptr[4];

		if (Buffptr(ptr) != 0) return last_half;
		pos = ptr[0] - (long)dma_buf;
	}
#ifndef __mcoldfire__
	else {
		Supexec(dma_position_super);
		pos = dma_count - (unsigned long)dma_buf;
	}
#endif
	return pos >= half_bytes && pos <= 2 * half_bytes;
}

static long hz200_super(void) {
	return *(volatile long *)0x4ba;
}

/* Refills the half that is not playing when the DMA has moved on. It may be
 * in the same half again after a long gap (slow frames: polls many halves
 * apart), so the time counts too: clearly more than a half's, or a poll just
 * before the change would overwrite what has not played */
void atari_sound_poll(void) {
	long now;
	int half;

	if (kind == SND_OFF) return;
	half = playing_half();
	now = Supexec(hz200_super);
	if (half != last_half || now - last_fill > half_ticks + half_ticks / 2 + 1) {
		fill(1 - half);
		last_half = half;
		last_fill = now;
	}
}

/* Before something that stops the polls (an alert, the file selector): the
 * buffer would repeat what it holds */
void atari_sound_hush(void) {
	if (kind == SND_OFF) return;
	emu_sound_flush();
	silence();
}

/* ------------------------------------------------------- open, close */

static int open_xbios(int freq) {
	USoundSpec want, have;

	memset(&want, 0, sizeof(want));
	want.frequency = freq;
	want.channels = src_ch;
	want.format = USoundFormatSigned8;
	want.samples = HALF_FRAMES;
	if (!USoundInitXbios(&want, &have, &usound)) return FALSE;
	half_frames = have.samples > HALF_FRAMES ? HALF_FRAMES : have.samples;
	dev_ch = have.channels;
	dev_bits = have.format == USoundFormatSigned8 ||
		have.format == USoundFormatUnsigned8 ? 8 : 16;
	dev_signed = have.format == USoundFormatSigned8 ||
		have.format == USoundFormatSigned16LSB || have.format == USoundFormatSigned16MSB;
	dev_swap = have.format == USoundFormatSigned16LSB || have.format == USoundFormatUnsigned16LSB;
	half_bytes = (long)half_frames * dev_ch * (dev_bits / 8);
	if (!(dma_buf = st_ram(2 * half_bytes))) {
		USoundDeinitXbios(&usound);
		return FALSE;
	}
	rate = have.frequency;
	silence();
	Setbuffer(SR_PLAY, dma_buf, dma_buf + 2 * half_bytes);
	Buffoper(SB_PLA_ENA | SB_PLA_RPT);
	return TRUE;
}

static int open_dma(void) {
#ifndef __mcoldfire__
	long snd = 0;

	if (Getcookie(C__SND, &snd) != C_FOUND || !(snd & 2)) return FALSE;
	half_frames = HALF_FRAMES;
	dev_ch = src_ch;
	dev_bits = 8;
	dev_signed = TRUE;
	dev_swap = FALSE;
	half_bytes = (long)half_frames * dev_ch;
	if (!(dma_buf = st_ram(2 * half_bytes))) return FALSE;
	silence();
	dma_rate = 2;			/* 25033 Hz */
	rate = 25033;
	dma_from = (unsigned long)dma_buf;
	dma_to = dma_from + 2 * half_bytes;
	Supexec(dma_start_super);
	return TRUE;
#else
	return FALSE;
#endif
}

/* On exit: returns FALSE on success else returns TRUE on error. The
 * emulator makes its samples at the device's rate (emu_sound_opened) */
int sdl_sound_init(int freq, int *stereo, int *sixteenbit) {
	long lock;

	emu_sound_flush();
	src_ch = *stereo + 1;
	if (open_xbios(freq)) {
		kind = SND_XBIOS;
	} else {
		/* Another program using the sound XBIOS keeps us out */
		lock = Locksnd();
		if (lock == 1) Unlocksnd();
		if (lock != SNDLOCKED && open_dma()) {
			kind = SND_DMA;
		} else {
			fprintf(stderr, "%s: no sound: %s\n", __func__, lock == SNDLOCKED ?
				"another program is using it, quit it and choose the sound device again" :
				"no DMA sound found");
			return TRUE;
		}
	}
	last_half = 0;
	last_fill = Supexec(hz200_super);
	half_ticks = half_frames * 200L / rate;
	emu_sound_opened(rate);
	*stereo = src_ch - 1;
	*sixteenbit = 0;
	return FALSE;
}

void sdl_sound_end(void) {
	if (kind == SND_XBIOS) {
		Buffoper(0);
		USoundDeinitXbios(&usound);
	}
#ifndef __mcoldfire__
	else if (kind == SND_DMA) {
		Supexec(dma_stop_super);
	}
#endif
	if (kind != SND_OFF) Mfree(dma_buf);
	kind = SND_OFF;
	emu_sound_closed();
}

#else

void atari_sound_poll(void) { }
void atari_sound_hush(void) { }

#endif	/* OSS_SOUND_SUPPORT */
