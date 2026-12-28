# the 3DS program the player's tests run (needs devkitARM, libctru and citro2d; aurora-test.3dsx is what it makes)
ifeq ($(strip $(DEVKITARM)),)
$(error "DEVKITARM isn't set")
endif
include $(DEVKITARM)/3ds_rules
ARCH = -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
aurora-test.3dsx: aurora-test.elf
	3dsxtool $< $@
aurora-test.elf: source/main.c
	$(CC) -O2 -Wall $(ARCH) -mword-relocations -D__3DS__ -I$(CTRULIB)/include -specs=3dsx.specs -o $@ $< -L$(CTRULIB)/lib -lcitro2d -lcitro3d -lctru -lm
clean:
	rm -f aurora-test.elf
