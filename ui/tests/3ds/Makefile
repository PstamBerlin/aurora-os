# the 3DS programs the player's tests run (needs devkitARM, libctru, citro2d and picasso; the .3dsx files are what it makes)
ifeq ($(strip $(DEVKITARM)),)
$(error "DEVKITARM isn't set")
endif
include $(DEVKITARM)/3ds_rules
ARCH = -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
all: aurora-test.3dsx light.3dsx
%.3dsx: %.elf
	3dsxtool $< $@
aurora-test.elf: source/main.c
light.elf: source/light.c light_shbin.h
%.elf:
	$(CC) -O2 -Wall $(ARCH) -mword-relocations -D__3DS__ -I. -I$(CTRULIB)/include -specs=3dsx.specs -o $@ $< -L$(CTRULIB)/lib -lcitro2d -lcitro3d -lctru -lm
light_shbin.h: source/light.v.pica
	picasso -o light.shbin $<
	(echo '#include <stdint.h>'; echo 'static const uint8_t __attribute__((aligned(4))) light_shbin[] = {'; xxd -i < light.shbin; echo '};'; echo '#define light_shbin_size sizeof(light_shbin)') > $@
clean:
	rm -f *.elf light.shbin light_shbin.h
