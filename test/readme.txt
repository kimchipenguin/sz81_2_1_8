Test net for sz81 on the Mac
============================

    test/host_test.sh             build and compare
    test/host_test.sh --update    write golden/ anew

Needs brew's SDL 1.2 (sdl12-compat). A run takes about a minute.

Two programs are built from the same host.c: the Atari front end as it is
(native.c, without SDL: sz81nhost), and sz81's former SDL front end
(sz81host), which the Atari build no longer has and which serves as the
reference. The native runs are compared with the SDL golden files, without
the surface hashes, unless golden/native-<name>.gold says otherwise.

host.c builds the whole program with -DPLATFORM_ATARI, so the code paths of
the Atari build run, and stands in for atari.c: it feeds a script (one
command per emulated frame, see scripts/), replaces SDL's clock, timer and
audio device so every run is the same, and prints at each "check" a hash of
the ZX picture, of the whole SDL surface and of the sound, plus the core's
option flags. After each run the settings file, saved states and printer
output are hashed too. "name.2.txt" continues in the folder of "name.txt".

Use it to show that a change moves code without changing what the program
does. After a wanted change in behaviour: look at the differences, then
--update.

Not covered: atari.c and native_gem.c (GEM window and drawing, menu,
dialogs, IKBD and joystick hooks, file selector), real sound output, the register
variables of the 68000 build (test the core on the Atari: atari/bench.c),
and speed. The surface hashes depend on the Mac's SDL, so golden/ belongs
to this machine.

run_fv_test.sh   fastvideo.c against the old conversion (run by host_test.sh)
unit_test.c      the BMP loader against SDL's, the PNG writer, the sound
                 buffer and sample formats, the Chroma colour masks (run
                 by host_test.sh)

atari_sound.c (the DMA hardware) is not covered here; it was checked with a
tone program in Hatari on Falcon, STE (TOS 1.62) and TT (TOS 3.06).
