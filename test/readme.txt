Test net for sz81 on the Mac
============================

    test/host_test.sh             build and compare
    test/host_test.sh --update    write golden/ anew

It needs nothing but the Mac's C compiler and zlib. A run takes about a
minute.

The Atari front end as it is (native.c, without SDL) is built for the Mac
as sz81nhost. golden/<name>.gold are the results of sz81's former SDL front
end, minus the hashes of its drawn surface; golden/native-<name>.gold, where
one exists, replaces them (--update writes those).

host.c builds the whole program with -DPLATFORM_ATARI, so the code paths of
the Atari build run, and stands in for atari.c: it feeds a script (one
command per emulated frame, see scripts/), replaces the clock, timer and
audio device so every run is the same, and prints at each "check" a hash of
the ZX picture and of the sound, plus the core's
option flags. After each run the settings file, saved states and printer
output are hashed too. "name.2.txt" continues in the folder of "name.txt".

Use it to show that a change moves code without changing what the program
does. After a wanted change in behaviour: look at the differences, then
--update.

Not covered: atari.c and native_gem.c (GEM window and drawing, menu,
dialogs, IKBD and joystick hooks, file selector), real sound output, the register
variables of the 68000 build (test the core on the Atari: atari/bench.c),
and speed.
unit_test.c      the BMP loader (by checksum), the PNG writer, the sound
                 buffer and sample formats, the Chroma colour masks (run
                 by host_test.sh)

atari_sound.c (the DMA hardware) is not covered here; it was checked with a
tone program in Hatari on Falcon, STE (TOS 1.62) and TT (TOS 3.06).
