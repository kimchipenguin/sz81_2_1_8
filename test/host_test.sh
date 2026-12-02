#!/bin/zsh
# The test net: builds sz81 for the Mac (host.c) and runs every script in
# scripts/, comparing what it prints with golden/.
#   test/host_test.sh            compare
#   test/host_test.sh --update   write golden/ anew (after a wanted change)
# Needs brew's SDL 1.2 (sdl12-compat).
set -u
T=${0:A:h}; R=$T/..; S=$R/source; B=$T/build
mkdir -p $B/obj
SOURCES=(sdl_main common sound z80 loadp sdl_engine sdl_hotspots sdl_input
	sdl_loadsave sdl_resources sdl_sound sdl_video fastvideo
	emu_config emu_control emu_keys pic pngmono emu_sound)
F=(-O1 -w -fcommon -D_GNU_SOURCE=1 "-DVERSION=\"$(<$S/VERSION)\"" -DENABLE_EMULATION_SPEED_ADJUST
	-DPLATFORM_ATARI '-DPACKAGE_DATA_DIR="data"' -DOSS_SOUND_SUPPORT -DLOAD_AND_SAVE
	-I$S -I/opt/homebrew/include)
objs=()
for f in $SOURCES; do
	cc $F -c $S/$f.c -o $B/obj/$f.o || exit 1
	objs+=($B/obj/$f.o)
done
cc $F -c $T/host.c -o $B/obj/host.o || exit 1
cc $objs $B/obj/host.o -L/opt/homebrew/lib -lSDL -lz -o $B/sz81host 2>&1 | grep -v "^ld: warning"
[[ -x $B/sz81host ]] || exit 1

# The picture drawing alone, against the old conversion
$T/run_fv_test.sh || exit 1
# The BMP loader against SDL's, the PNG writer, the frame timer
cc -O1 -w -fcommon -DOSS_SOUND_SUPPORT -DPLATFORM_ATARI -I$S -I/opt/homebrew/include $T/unit_test.c $S/pic.c $S/pngmono.c $S/emu_sound.c -L/opt/homebrew/lib -lSDL -lz -o $B/unit && (cd $R && $B/unit $B) || exit 1

# One run in a fresh folder; "name.2.txt" continues in the folder of
# "name.txt" (it sees the settings and states that one wrote)
bad=0
all=($T/scripts/*.txt(on))
for script in ${all:#*.2.txt} ${(M)all:#*.2.txt}; do
	name=${script:t:r}
	W=$B/run/${name%.2}
	if [[ $name != *.2 ]]; then
		rm -rf $W; mkdir -p $W
		cp -R $R/data $W/data
		cp $R/games-etc/*.p $R/games-etc/pipepanic/*.p $R/games-etc/mctemplate/*.p $W/
	fi
	out=$B/$name.out
	(cd $W && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy $B/sz81host $script) 2>$B/$name.err \
		| grep -E "^(poll|savestate|loadstate)" > $out
	st=${pipestatus[1]}
	# What the run left behind: settings, states, printer output
	(cd $W && find local -type f | sort | while read f; do echo "file $f $(md5 -q $f)"; done) >> $out
	[[ $st != 0 ]] && echo "exit status $st" >> $out
	if [[ ${1:-} == --update ]]; then
		cp $out $T/golden/$name.gold; echo "wrote golden/$name.gold ($(wc -l < $out | tr -d ' ') lines)"
	elif cmp -s $out $T/golden/$name.gold; then
		echo "ok   $name"
	else
		echo "FAIL $name"; diff $T/golden/$name.gold $out | head -6; bad=1
	fi
done
exit $bad
