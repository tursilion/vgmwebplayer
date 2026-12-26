# Animusic-style bouncing balls visualizer
NAME    = BALLS
OBJECTS = main.o balltext.o
# -O2: the busiest frames are right at the 60Hz budget with -Os
OPT     = -O2

include ../../common/player.mk

# main.c includes the animation tables directly
$(BUILD)/main.o: ani1.c
