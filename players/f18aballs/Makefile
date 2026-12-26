# Animusic-style bouncing balls visualizer, F18A GPU version
# Two programs: main.c is the CPU stub (music player, copies the note data
# to VDP for the GPU), f18amain.c is the visualizer, built to run on the
# F18A GPU from VDP >1C00 (gpu.ld, crt0_gpu.asm) and embedded in the stub.
NAME    = F18_BALLS
# the music players are custom copies in this folder (customplayers.h), so
# libtivgm2 is not linked
OBJECTS = main.o balltext.o gpuimage.o CPlayerCommonHandEdit.o \
          realPlayerTIHandEdit.o realPlayerTIHandlers.o \
          mutePlayerTIHandEdit.o mutePlayerTIHandlers.o
# -O2: the busiest frames are right at the 60Hz budget with -Os
OPT     = -O2

include ../../common/player.mk

LIBS = -lti99

OBJCOPY = $(TMS9900_DIR)/tms9900-objcopy
GPUBUILD = $(BUILD)/gpu

# ---- GPU program: linked at >1C00, no libraries (libti99 talks to the
# VDP ports, the GPU reads and writes VDP RAM directly)
$(GPUBUILD)/crt0_gpu.o: crt0_gpu.asm | $(GPUBUILD)
	$(GAS) $< -o $@

$(GPUBUILD)/f18amain.o: f18amain.c ani1.c | $(GPUBUILD)
	cd $(GPUBUILD) && $(CC) $(CURDIR)/$< $(CFLAGS) -I$(LIBTI99) -o $@

$(GPUBUILD)/f18amain.elf: $(GPUBUILD)/crt0_gpu.o $(GPUBUILD)/f18amain.o gpu.ld
	$(LD) $(GPUBUILD)/crt0_gpu.o $(GPUBUILD)/f18amain.o -N -M -T gpu.ld -o $@ > $(GPUBUILD)/f18amain.map
	@awk '$$2=="__gpu_image_end"{i=$$1} $$2=="__gpu_end"{e=$$1} END{printf "f18aballs GPU: image >1C00->%X (%d bytes), bss ends >%X, VDP free to >3BE4: %d, to >4000: %d\n", strtonum(i), strtonum(i)-0x1C00, strtonum(e), 0x3BE4-strtonum(e), 0x4000-strtonum(e)}' $(GPUBUILD)/f18amain.map

# text, rodata and data as one block (bss is not in the image)
$(GPUBUILD)/f18amain.bin: $(GPUBUILD)/f18amain.elf
	$(OBJCOPY) -O binary -j .text -j .data $< $@

$(BUILD)/gpuimage.o: gpuimage.asm $(GPUBUILD)/f18amain.bin | $(BUILD)
	$(GAS) -I $(GPUBUILD) $< -o $@

$(GPUBUILD):
	mkdir -p $@

# ---- test only: a copy of the program next to F18_BALLS2 (the test song),
# with the EA5 next-file flag (offset 128, after the TIFILES header) set to
# >FFFF so the loader goes on to F18_BALLS2. Only this copy is patched, the
# one in dist/ is left alone.
all: $(CURDIR)/$(NAME)1

$(CURDIR)/$(NAME)1: $(DIST)/$(NAME)1
	cp $< $@
	printf '\377\377' | dd of=$@ bs=1 seek=128 count=2 conv=notrunc status=none
