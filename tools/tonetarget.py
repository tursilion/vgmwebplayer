#!/usr/bin/env python3
# Generates tonetarget[] for the balls visualizers (players/*/ani1.c).
#
# The 22 tone targets (tones[] in ani1.c) are numbered left to right by
# column, and where two share a column the lower one on screen comes first,
# so target number = pitch rank: 0 lowest, 21 highest.
#
# Pitch is binned by whole semitones (nearest note to the tone counter) over
# A2-C#7. Bass and the very top get 3 semitones per target, the middle
# (A3-A#5, where melody and chords live) gets 2. Anything lower goes to
# target 0, anything higher to target 21.
#
# usage: tonetarget.py          prints the C table
#        tonetarget.py --report prints the note range of each target

import math
import sys

CLOCK = 111860.78       # 3579545 / 32
LOW = 45                # MIDI note of the bottom of target 0 (A2)
SIZES = [3]*4 + [2]*13 + [3]*5     # semitones per target, low to high
assert len(SIZES) == 22

# MIDI note -> target
edges = []
n = LOW
for t, s in enumerate(SIZES):
    edges.append((n, n + s - 1, t))
    n += s
HIGH = n - 1            # C#7

def target_of_note(m):
    if m < LOW:
        return 0
    if m > HIGH:
        return 21
    for lo, hi, t in edges:
        if lo <= m <= hi:
            return t

def note_of_counter(c):
    f = CLOCK / (c if c else 1024)
    return round(69 + 12 * math.log2(f / 440))

NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B']
def name(m):
    return NAMES[m % 12] + str(m // 12 - 1)

table = [target_of_note(note_of_counter(c)) for c in range(1024)]

if '--report' in sys.argv:
    for lo, hi, t in edges:
        cs = [c for c in range(1, 1024) if table[c] == t]
        print('target %2d: %-4s-%-4s  counters %4d-%4d' % (t, name(lo), name(hi), min(cs), max(cs)))
else:
    print('const unsigned char tonetarget[1024] = {')
    print(','.join(str(v) for v in table))
    print('};')
