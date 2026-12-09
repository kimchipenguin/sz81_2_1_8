#!/bin/zsh
# The test net: builds sz81 for the Mac (host.c) and runs every script in
# scripts/, comparing what it prints with golden/.
#   test/host_test.sh            compare
#   test/host_test.sh --update   write golden/ anew (after a wanted change)
set -u
T=${0:A:h}; R=$T/..; S=$R/source; B=$T/build
# The Atari front end (native.c), built for the Mac
NF=(-O1 -w -fcommon -D_GNU_SOURCE=1 "-DVERSION=\"$(<$S/VERSION)\"" -DENABLE_EMULATION_SPEED_ADJUST
	-DPLATFORM_ATARI -DSZ81_NATIVE -DSZ81_HOST '-DPACKAGE_DATA_DIR="data"' -DOSS_SOUND_SUPPORT
	-DLOAD_AND_SAVE -I$S/native -I$S)
mkdir -p $B/nobj
nobjs=()
for f in common sound z80 loadp sdl_loadsave emu_config emu_control emu_keys emu_sound pic pngmono chroma native; do
	cc $NF -c $S/$f.c -o $B/nobj/$f.o || exit 1
	nobjs+=($B/nobj/$f.o)
done
cc $NF -c $T/host.c -o $B/nobj/host.o || exit 1
cc $nobjs $B/nobj/host.o -lz -o $B/sz81nhost || exit 1

# The BMP loader, the PNG writer, the frame timer
cc -O1 -w -fcommon -DOSS_SOUND_SUPPORT -DPLATFORM_ATARI -I$S/native -I$S $T/unit_test.c $S/pic.c $S/pngmono.c $S/emu_sound.c $S/chroma.c -lz -o $B/unit && (cd $R && $B/unit $B) || exit 1

bad=0
all=($T/scripts/*.txt(on))

# Every script. golden/<name>.gold are the results of sz81's former SDL
# front end, minus the drawn surface; golden/native-<name>.gold, where one
# exists, replaces it (--update writes those)
for script in ${all:#*.2.txt} ${(M)all:#*.2.txt}; do
	name=${script:t:r}
	W=$B/nrun/${name%.2}
	if [[ $name != *.2 ]]; then
		rm -rf $W; mkdir -p $W
		cp -R $R/data $W/data
		cp $R/games-etc/*.p $R/games-etc/pipepanic/*.p $R/games-etc/mctemplate/*.p $W/
	fi
	out=$B/native-$name.out
	(cd $W && $B/sz81nhost $script) 2>$B/native-$name.err \
		| grep -E "^(poll|savestate|loadstate|function)" | sed -E 's/ surface [0-9a-f]+ [0-9]+x[0-9]+//' > $out
	st=${pipestatus[1]}
	(cd $W && find local -type f | sort | while read f; do echo "file $f $(md5 -q $f)"; done) >> $out
	[[ $st != 0 ]] && echo "exit status $st" >> $out
	ref=$T/golden/native-$name.gold
	if [[ ! -f $ref && $name != keys ]]; then
		ref=$B/$name.ref
		sed -E 's/ surface [0-9a-f]+ [0-9]+x[0-9]+//' $T/golden/$name.gold > $ref
	fi
	if [[ ${1:-} == --update ]]; then
		cp $out $T/golden/native-$name.gold; echo "wrote golden/native-$name.gold"
	elif cmp -s $out $ref; then
		echo "ok   $name"
	else
		echo "FAIL $name"; diff $ref $out | head -6; bad=1
	fi
done
exit $bad
