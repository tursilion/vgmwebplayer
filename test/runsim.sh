#!/bin/bash
# Run each visualizer headless in ti99sim with test/ab_psg.sbf at >A000
# and a sample text block at >FF80.
#
# usage: test/runsim.sh [player ...] [-- extra ti99sim args]
#   players default to all of dist/*1
# env: SIM (simulator dir), MAX (instruction budget), SONG (sbf file)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(dirname "$HERE")
SIM=${SIM:-/mnt/d/work/ti/ti_sim_claude}
MAX=${MAX:-40000000}
SONG=${SONG:-$HERE/ab_psg.sbf}
WORK=$ROOT/build/simtest
mkdir -p "$WORK"

players=()
while [ $# -gt 0 ] && [ "$1" != "--" ]; do players+=("$1"); shift; done
[ "$1" == "--" ] && shift
if [ ${#players[@]} -eq 0 ]; then
	for f in "$ROOT"/dist/*1; do b=$(basename "$f"); players+=("${b%1}"); done
fi

# 16-bit big endian word
w16() { printf "\\x$(printf %02x $(($1>>8&255)))\\x$(printf %02x $(($1&255)))"; }

# sample text block: 4 lines of 32 chars
TEXTBLK=$WORK/text.bin
{
	printf '%-32s' "  Text line 0: song title"
	printf '%-32s' "  Text line 1: composer"
	printf '%-32s' "  Text line 2: conversion"
	printf '%-32s' "  Text line 3: extra"
} > "$TEXTBLK"

for P in "${players[@]}"; do
	P=$(echo "$P" | tr a-z A-Z)
	D=$WORK/$P
	rm -rf "$D"; mkdir -p "$D"
	# strip TIFILES headers, the last program file chains on to the song
	n=1
	while [ -f "$ROOT/dist/$P$n" ]; do
		tail -c +129 "$ROOT/dist/$P$n" > "$D/$P$n"
		n=$((n+1))
	done
	last=$((n-1))
	printf '\xff\xff' | dd of="$D/$P$last" bs=1 seek=0 count=2 conv=notrunc status=none
	# song and text files (EA5 length word = data size, as TI's loader expects)
	len=$(stat -c %s "$SONG")
	{ w16 0xffff; w16 $len; w16 0xa000; cat "$SONG"; } > "$D/$P$n"
	n=$((n+1))
	{ w16 0; w16 128; w16 0xff80; cat "$TEXTBLK"; } > "$D/$P$n"

	# stop when the player chains to the next file (the PI device can't be simulated)
	ea5ld=$(awk '$2=="EA5LD"{printf "%X", strtonum($1)}' "$ROOT/build/$(echo $P | tr A-Z a-z)/$P.map")

	echo "=== $P"
	(cd "$SIM/build" && ./ti99sim --nodsr --nodisk --ea5 "$D/${P}1" --stoppc $ea5ld --max $MAX "$@" 2>&1) > "$D/sim.log" || true
	grep -E "^ea5:|start at|CATCH|HALT|stopped after|recent PCs" "$D/sim.log"
	if grep -q "STOPPC hit" "$D/sim.log"; then
		echo "chain load: reached EA5LD (>$ea5ld) at $(grep -oE 'STOPPC hit at insn [0-9]+' "$D/sim.log" | grep -oE '[0-9]+$') instructions"
	else
		echo "chain load: not reached"
	fi
	grep -E '^ *[0-9]+\|' "$D/sim.log" | grep -vE '^ *[0-9]+\| *$' || true
done
