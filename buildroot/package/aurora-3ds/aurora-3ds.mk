################################################################################
#
# aurora-3ds
#
################################################################################

# the same source, patches and options as tools/azahar/build.sh, whose result GitHub's ARM runner plays games with
AURORA_3DS_VERSION = 2127.1.1
AURORA_3DS_SOURCE = azahar-unified-source-$(AURORA_3DS_VERSION).tar.xz
AURORA_3DS_SITE = https://github.com/azahar-emu/azahar/releases/download/$(AURORA_3DS_VERSION)
AURORA_3DS_LICENSE = GPL-2.0-or-later
AURORA_3DS_LICENSE_FILES = LICENSE.txt
AURORA_3DS_SUPPORTS_IN_SOURCE_BUILD = NO
AURORA_3DS_DEPENDENCIES = libegl libgles
AURORA_3DS_AZAHAR = $(BR2_EXTERNAL_BANANA_PATH)/../tools/azahar

define AURORA_3DS_OUR_PATCHES
	$(APPLY_PATCHES) $(@D) $(AURORA_3DS_AZAHAR) \*.patch
endef
AURORA_3DS_POST_PATCH_HOOKS += AURORA_3DS_OUR_PATCHES

# (sed and not grep: a # in a make function is a comment's start. Azahar's own libraries go into the core: one file)
AURORA_3DS_CONF_OPTS = $(shell sed -n '/^-D/p' $(AURORA_3DS_AZAHAR)/options) -DBUILD_SHARED_LIBS=OFF
# link-time optimization needs an archiver that indexes LTO objects (see bananads.mk)
ifeq ($(BR2_TOOLCHAIN_EXTERNAL),y)
AURORA_3DS_CONF_OPTS += \
	-DCMAKE_AR=$(TOOLCHAIN_EXTERNAL_CROSS)gcc-ar \
	-DCMAKE_RANLIB=$(TOOLCHAIN_EXTERNAL_CROSS)gcc-ranlib
endif
AURORA_3DS_MAKE_OPTS = citra_libretro

define AURORA_3DS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $$(find $(AURORA_3DS_BUILDDIR) -name azahar_libretro.so | head -n 1) \
		$(TARGET_DIR)/usr/share/aurora-3ds/azahar_libretro.so
endef

$(eval $(cmake-package))
