# libtivgm2 - copied from vgmcomp2/Players/libtivgm2 (asm only, no test code)
# Built into ../../build/lib/libtivgm2.a

ROOT  := $(abspath ../..)
include $(ROOT)/common/tools.mk

BUILD := $(ROOT)/build/lib

OBJECT_LIST = \
  CPlayerCommonHandEdit.o \
  CPlayerTIHandEdit.o \
  CPlayerTI30Hz.o \
  CPlayerTIHandlers.o \
  CPlayerTISfx.o \
  CPlayerTISfx30Hz.o \
  CPlayerTISfxHandlers.o \
  CSIDPlayTIHandEdit.o \
  CSIDPlayTI30Hz.o \
  CSIDPlayTIHandlers.o

OBJS = $(addprefix $(BUILD)/,$(OBJECT_LIST))

.PHONY: all clean
all: $(BUILD)/libtivgm2.a

$(BUILD)/libtivgm2.a: $(OBJS)
	rm -f $@
	$(AR) rcs $@ $(OBJS)

$(BUILD)/%.o: %.asm | $(BUILD)
	$(GAS) $< -o $@

$(BUILD):
	mkdir -p $@

clean:
	rm -rf $(BUILD)
