# Shared build rules for the VGM web player visualizers.
# A player Makefile sets NAME (EA5 base name, max 9 chars), OBJECTS (its
# own objects) and then includes this file. Builds go to ../../build/<player>.

ROOT       := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
include $(ROOT)/common/tools.mk

PLAYER     := $(notdir $(CURDIR))
BUILD      := $(ROOT)/build/$(PLAYER)
DIST       ?= $(ROOT)/dist

INCPATH    = -I$(LIBTI99) -I$(ROOT)/common -I$(ROOT)/lib/libtivgm2
LIBPATH    = -L$(LIBTI99)/buildti -L$(ROOT)/build/lib
LIBS       = -ltivgm2 -lti99
OPT       ?= -Os
CFLAGS     = $(OPT) -std=c99 -c -s --save-temp -DTI99 -fno-builtin -fno-function-cse
LDFLAGS    = -N -M -T $(ROOT)/common/vgmweb.ld

COMMON_OBJ = $(BUILD)/crt0_ea5.o $(BUILD)/vgmweb.o $(BUILD)/vdpfast.o $(BUILD)/ea5ld.o
ALL_OBJ    = $(COMMON_OBJ) $(addprefix $(BUILD)/,$(OBJECTS))

.PHONY: all clean
all: $(DIST)/$(NAME)1

$(DIST)/$(NAME)1: $(ALL_OBJ) $(ROOT)/build/lib/libtivgm2.a $(ROOT)/common/vgmweb.ld $(ROOT)/common/player.mk
	@mkdir -p $(DIST)
	$(LD) $(ALL_OBJ) $(LIBPATH) $(LIBS) $(LDFLAGS) -o $(BUILD)/$(NAME).elf > $(BUILD)/$(NAME).map
	cd $(BUILD) && rm -f $(NAME)? && $(ELF2EA5) $(NAME).elf $(NAME) > elf2ea5.log
	cp $(BUILD)/$(NAME)? $(DIST)/
	@awk '$$2=="__prog_end"{p=$$1} $$2=="__load_end"{l=$$1} END{printf "$(PLAYER): program ends >%X, load ends >%X, runtime stack %d bytes\n", strtonum(p), strtonum(l), 0x4000-strtonum(p)}' $(BUILD)/$(NAME).map

$(BUILD)/crt0_ea5.o: $(ROOT)/common/crt0_ea5.asm | $(BUILD)
	$(GAS) $< -o $@

$(BUILD)/ea5ld.o: $(ROOT)/common/ea5ld.a99 | $(BUILD)
	$(GAS) $< -o $@

$(BUILD)/vdpfast.o: $(ROOT)/common/vdpfast.asm | $(BUILD)
	$(GAS) $< -o $@

$(BUILD)/vgmweb.o: $(ROOT)/common/vgmweb.c $(ROOT)/common/vgmweb.h | $(BUILD)
	cd $(BUILD) && $(CC) $< $(CFLAGS) $(INCPATH) -o $@

# optional: text for the balls players (add balltext.o to OBJECTS)
$(BUILD)/balltext.o: $(ROOT)/common/balltext.asm | $(BUILD)
	$(GAS) $< -o $@

$(BUILD)/%.o: %.c $(wildcard *.h) $(ROOT)/common/vgmweb.h | $(BUILD)
	cd $(BUILD) && $(CC) $(CURDIR)/$< $(CFLAGS) $(INCPATH) -o $@

$(BUILD)/%.o: %.asm | $(BUILD)
	$(GAS) $< -o $@

$(BUILD):
	mkdir -p $@

clean:
	rm -rf $(BUILD) $(DIST)/$(NAME)?
