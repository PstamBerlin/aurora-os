################################################################################
#
# aurora-3ds
#
################################################################################

# Aurora OS: the emulator part of Peel 3DS's release for BananaOS (the zip the Store's "peel3ds" entry installs), so
# 3DS games run straight from the home screen with no app. Only what plays a game with OpenGL (the default): the
# frontend, Azahar's core, Peel's Mesa driver, run-peel and the files it reads. Left out: Peel's library app, its fonts
# and pictures, and the Vulkan core and Mali driver (experimental in Peel, ~100 MB: more than the system slot has).
AURORA_3DS_VERSION = 0.3.0
AURORA_3DS_SOURCE = Peel-3DS-v$(AURORA_3DS_VERSION)-BananaOS-aarch64.zip
AURORA_3DS_SITE = https://github.com/ievy3/Peel-3DS/releases/download/v$(AURORA_3DS_VERSION)
AURORA_3DS_LICENSE = GPL-3.0-or-later (Peel), GPL-2.0-or-later (Azahar), MIT (Mesa), others (runtime/licenses)
AURORA_3DS_LICENSE_FILES = runtime/licenses/THIRD-PARTY-NOTICES.txt

define AURORA_3DS_EXTRACT_CMDS
	$(UNZIP) -q -d $(@D)/zip $(AURORA_3DS_DL_DIR)/$(AURORA_3DS_SOURCE)
	mv $(@D)/zip/store/apps/peel3ds/* $(@D)/ && rm -rf $(@D)/zip
endef

define AURORA_3DS_INSTALL_TARGET_CMDS
	$(INSTALL) -d $(TARGET_DIR)/usr/share/aurora-3ds/runtime
	cp -a $(@D)/run-peel $(@D)/VERSION $(@D)/manage.py $(@D)/vendor $(TARGET_DIR)/usr/share/aurora-3ds/
	cd $(@D)/runtime && cp -a azahar_libretro.so azahar_dynamic_libretro.so peel peel-cia menutrim core-options.cfg \
		cheats.db opendsp.cdc pinyin.bin peel-runtime.json whats-new.tsv mesa licenses \
		$(TARGET_DIR)/usr/share/aurora-3ds/runtime/
	chmod 0755 $(TARGET_DIR)/usr/share/aurora-3ds/run-peel $(TARGET_DIR)/usr/share/aurora-3ds/runtime/peel \
		$(TARGET_DIR)/usr/share/aurora-3ds/runtime/peel-cia $(TARGET_DIR)/usr/share/aurora-3ds/runtime/menutrim
endef

$(eval $(generic-package))
