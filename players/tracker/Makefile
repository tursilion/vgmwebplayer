# Protracker-style visualizer: four scrolling note channels and fake scopes
NAME    = TRACKER
OBJECTS = tracker.o trackinit.o scope.o
OPT     = -O2

include ../../common/player.mk

# startup code only needs to be small
$(BUILD)/trackinit.o: OPT = -Os
