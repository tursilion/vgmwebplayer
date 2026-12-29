# Toolchain locations ( set in environment to override )
TMS9900_DIR ?= /home/tursi/newtms9900-gcc/newgcc9900/bin
ELF2EA5_DIR ?= /home/tursi/gcc9900/bin
LIBTI99     ?= /mnt/d/work/libti99ALL

GAS     = $(TMS9900_DIR)/tms9900-as
LD      = $(TMS9900_DIR)/tms9900-ld
CC      = $(TMS9900_DIR)/tms9900-gcc
AR      = $(TMS9900_DIR)/tms9900-ar
OBJCOPY = $(TMS9900_DIR)/tms9900-objcopy
# elf2ea5 from the Elf2BankedCart tools - writes TIFILES EA5 images, pre-split to 8k
ELF2EA5 = $(ELF2EA5_DIR)/elf2ea5
