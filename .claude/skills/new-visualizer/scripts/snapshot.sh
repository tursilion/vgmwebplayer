#!/bin/bash
# Snapshot VRAM and RAM mid-song, so the screen can be checked even where the
# sim's text dump can't show it (bitmap mode, characters >= 128).
# usage: snapshot.sh <player> <frame number>
# Writes snap_vram.bin (16K VRAM), snap_ram.bin (>2000->3FFF) and
# snap_hram.bin (>A000->FFFF) in /mnt/d/work/ti/ti_sim_claude/build and
# prints the file paths. Decode them with a small python script, e.g. read
# the name table (>0000 graphics, >1800 bitmap) and map chars back to state.
set -e
ROOT=$(cd "$(dirname "$0")/../../../.." && pwd)
P=$1; F=${2:-500}
NAME=$(awk '/^NAME/{print $3}' "$ROOT/players/$P/Makefile")
S=$(awk '$2=="SongLoop"{printf "%X", strtonum($1)}' "$ROOT/build/$P/$NAME.map")
"$ROOT/test/runsim.sh" "$P" -- --snap "$S" --snapskip "$F" > /dev/null
grep -E 'SNAP' "$ROOT/build/simtest/$NAME/sim.log"
ls /mnt/d/work/ti/ti_sim_claude/build/snap_*.bin
