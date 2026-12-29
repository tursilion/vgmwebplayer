# Music box launcher - just chain loads RND1
# Kept out of dist/ so it is not copied into the server's viz folder
NAME    = MUSICBOX
OBJECTS = main.o
DIST    = $(ROOT)/dist/launcher

include ../common/player.mk

# Cartridge version - the same launcher running from an 8K ROM at >6000
CART     = JUKEBOX
CART_OBJ = $(BUILD)/crt0_cart.o $(BUILD)/ea5ld_cart.o $(BUILD)/vgmweb.o $(addprefix $(BUILD)/,$(OBJECTS))

.PHONY: cart clean-cart
cart: $(DIST)/$(CART)8.bin

$(DIST)/$(CART)8.bin: $(CART_OBJ) cart.ld Makefile
	@mkdir -p $(DIST)
	$(LD) $(CART_OBJ) $(LIBPATH) -lti99 -N -M -T cart.ld -o $(BUILD)/$(CART).elf > $(BUILD)/$(CART).map
	$(OBJCOPY) -O binary --gap-fill 0xff --pad-to 0x8000 $(BUILD)/$(CART).elf $@
	@test `stat -c %s $@` -eq 8192 || { echo "$@ is not 8K"; rm -f $@; exit 1; }

# CART moves the loader's writable data out of ROM
$(BUILD)/ea5ld_cart.o: $(ROOT)/common/ea5ld.a99 | $(BUILD)
	$(GAS) --defsym CART=1 $< -o $@

clean: clean-cart
clean-cart:
	rm -f $(DIST)/$(CART)8.bin
