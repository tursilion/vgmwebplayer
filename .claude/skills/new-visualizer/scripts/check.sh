#!/bin/bash
# Measure a built visualizer in ti99sim: frame timing over one pass of the
# test song, deepest C stack, startup stack, and the chain load.
# usage: check.sh <player folder name> [extra ti99sim args]
#   e.g. check.sh fft
# env SPANPROF=file also writes a per-PC cycle profile of the worst frame
set -e
ROOT=$(cd "$(dirname "$0")/../../../.." && pwd)
P=$1; shift || true
[ -n "$P" ] || { echo "usage: $0 <player> [sim args]"; exit 1; }
NAME=$(awk '/^NAME/{print $3}' "$ROOT/players/$P/Makefile")
B=$ROOT/build/$P
OBJDUMP=/home/tursi/newtms9900-gcc/newgcc9900/bin/tms9900-objdump
SIMDIR=/mnt/d/work/ti/ti_sim_claude/build
sym() { awk -v s="$1" '$2==s{printf "%X", strtonum($1)}' "$B/$NAME.map"; }

# frame span: from just after the first WAIT_VBLANK (movb @>8802 after tb 2)
# back to the start of that wait (clr r12, 6 bytes earlier)
W=$($OBJDUMP -d "$B/$NAME.elf" | grep -A3 'tb 2' | grep -m1 -E 'movb @>8802' | awk '{print $1}' | tr -d :)
[ -n "$W" ] || { echo "no WAIT_VBLANK found (polling player? use --spanpc on its poll function)"; }
EXTRA=()
[ -n "$W" ] && EXTRA+=(--spanpc "$W" "$(printf %X $((0x$W-6)))")
[ -n "$SPANPROF" ] && EXTRA+=(--spanprof "$SPANPROF")

"$ROOT/test/runsim.sh" "$P" -- --minword 8314 "${EXTRA[@]}" "$@" > /dev/null
LOG=$ROOT/build/simtest/$NAME/sim.log
grep -E 'SPAN' "$LOG" || true
MS=$(grep -oE 'MINWORD @8314: >[0-9A-F]+' "$LOG" | grep -oE '[0-9A-F]+$')
[ -n "$MS" ] && echo "deepest C stack during the run: $((0x4000-0x$MS)) bytes (sim stops at EA5LD; allow ~30 more for dsrlnkraw)"
grep -E 'HALT|CATCH' "$LOG" || true
if grep -q 'STOPPC hit' "$LOG"; then echo "chain load: reached EA5LD"; else echo "chain load: NOT reached"; fi

# startup stack: run to StartSong only
S=$(sym StartSong)
D=$ROOT/build/simtest/initstk; rm -rf "$D"; mkdir -p "$D"
tail -c +129 "$ROOT/dist/${NAME}1" > "$D/I1"
(cd "$SIMDIR" && ./ti99sim --nodsr --nodisk --ea5 "$D/I1" --stoppc "$S" --minword 8314 --max 20000000 2>&1) | grep -oE 'MINWORD @8314: >[0-9A-F]+' | grep -oE '[0-9A-F]+$' | while read m; do
	LE=$(awk '$2=="__load_end"{print strtonum($1)}' "$B/$NAME.map")
	echo "startup stack: $((0x4000-0x$m)) bytes; room above load end: $((0x4000-LE)) bytes (__init_stack in common/vgmweb.ld must cover the startup use)"
done
awk '$2=="__prog_end"{p=strtonum($1)} $2=="__load_end"{l=strtonum($1)} END{printf "program ends >%X, load ends >%X\n", p, l}' "$B/$NAME.map"
