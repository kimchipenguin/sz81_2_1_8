/* z81/xz81, Linux console and X ZX81/ZX80 emulators.
 * Copyright (C) 1994 Ian Collier. z81 changes (C) 1995-2001 Russell Marks.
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

#ifndef _Z80_H_
#define _Z80_H_
#define Z80_quit  1
#define Z80_NMI   2
#define Z80_reset 3
#define Z80_load  4
#define Z80_save  5
#define Z80_log   6

extern int hsize,vsize;
extern int interrupted;
extern unsigned char* const scrnbmp;
extern unsigned char* const scrnbmpc;
extern unsigned long frames;
extern int ay_reg;

/* variables to be stored in a save state */
/* ZX81 and display state */
extern unsigned long frames;
extern int framewait;
extern int vsx;
extern int vsy;
extern int RasterX;
extern int RasterY;
extern int S_RasterX;
extern int S_RasterY;

extern int nmi_pending, hsync_pending;
extern int NMI_generator;
extern int VSYNC_state, HSYNC_state, SYNC_signal;
extern int psync, sync_len;
extern int rowcounter;
extern int hsync_counter;

extern int VSYNC_TOLERANCEMIN;
extern int VSYNC_TOLERANCEMAX;
extern int FRAME_SCAN;

extern bool rowcounter_hold;
extern bool running_rom;
extern bool frameNotSync;

/* Z80 state */
#include "z80regs.h"
extern unsigned char b, c, d, e;
extern unsigned char r, a1, f1, b1, c1, d1, e1, h1, l1, i, iff1, iff2, im;
extern unsigned short ix, iy, sp;
extern unsigned char radjust;
extern unsigned char ixoriy, new_ixoriy;
extern unsigned char intsample;
extern unsigned char op;
extern unsigned short m1cycles;

/* ZX80 state variables */
extern int scanlineCounter;
extern int videoFlipFlop1Q;
extern int videoFlipFlop2Q;
extern int videoFlipFlop3Q;
extern int videoFlipFlop3Clear;
extern int prevVideoFlipFlop3Q;
extern int lineClockCarryCounter;
extern int scanline_len;
extern int sync_type;
extern int nosync_lines;
extern bool vsyncFound;

extern void mainloop();
#ifdef Z80_ASM
extern void zx81_asm_loop(void);
extern int z80_core_c;
#endif
extern void z80_reset(void);
extern void setDisplayBoundaries(void);

/* Memory is one flat 64K image of what the Z80 sees (mem, see common.c):
 * mirrored pages are kept as copies, so a read is one array access. Each
 * byte has a write class in wtab: plain, mirrored at addr^0x8000 (16K RAM),
 * read-only, or slow (more mirrors, the Quicksilva AY and UDG addresses),
 * which goes through mem_store_slow(). The 68k assembler core uses the
 * same tables. */
#define fetch(x) (mem[(unsigned short)(x)])
#define fetch2(x) ((fetch((x)+1)<<8)|fetch(x))
#define fetchm(x) (pc<0xC000 ? fetch(pc) : fetch(pc&0x7fff))

#define WT_PLAIN  0
#define WT_MIRROR 0x80
#define WT_ROM    1
#define WT_SLOW   2

static inline void storefunc(unsigned short ad,unsigned char b){
   switch(wtab[ad]){
   case WT_PLAIN: mem[ad]=b; break;
   case WT_MIRROR: mem[ad]=b; mem[ad^0x8000]=b; break;
   case WT_ROM: break;
   default: mem_store_slow(ad,b);
   }
}
#define store(x,y) storefunc(x,y)

/* two-byte stores never reach the AY or UDG checks (as in xz80) */
static inline void store2func(unsigned short ad,unsigned char hi,unsigned char lo){
   unsigned short ad1=ad+1;
   if(wtab[ad]==WT_MIRROR && wtab[ad1]==WT_MIRROR){
      mem[ad]=lo; mem[ad^0x8000]=lo;
      mem[ad1]=hi; mem[ad1^0x8000]=hi;
   }
   else
      mem_store2_slow(ad,hi,lo);
}
#define store2b(x,hi,lo) store2func(x,hi,lo)
#define store2(x,y) store2b(x,(y)>>8,(y)&0xFF)

#define bc ((b<<8)|c)
#define de ((d<<8)|e)
#define hl ((h<<8)|l)

#endif

