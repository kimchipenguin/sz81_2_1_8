# The phase D prototype (gemproto.c): make, then run GEMPROTO.PRG (68000)
# or GEMPRO20.PRG (68020 and up)
CC=m68k-atari-mint-gcc
CFLAGS=-O2 -fomit-frame-pointer -Wall -I../..

all: GEMPROTO.PRG GEMPRO20.PRG

GEMPROTO.PRG: gemproto.c ../../fastvideo.c zxscreen.h
	$(CC) -m68000 $(CFLAGS) gemproto.c ../../fastvideo.c -lgem -o $@

GEMPRO20.PRG: gemproto.c ../../fastvideo.c zxscreen.h
	$(CC) -m68020-60 $(CFLAGS) gemproto.c ../../fastvideo.c -lgem -o $@

clean:
	rm -f *.PRG
