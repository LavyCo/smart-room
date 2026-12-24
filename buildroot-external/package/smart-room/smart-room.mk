################################################################################
#
# smart-room
#
################################################################################

SMART_ROOM_VERSION = 0.3.0
SMART_ROOM_SITE = $(abspath $(BR2_EXTERNAL_SMARTROOM_PATH)/..)
SMART_ROOM_SITE_METHOD = local

SMART_ROOM_DEPENDENCIES = libgpiod c-periphery i2c-tools

define SMART_ROOM_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -B -C $(@D) \
		CC="$(TARGET_CC)" \
		CFLAGS="$(TARGET_CFLAGS) -Wall -Wextra -Iinclude -DSMART_ROOM_SYSTEM_CONFIG" \
		BIN_DIR=bin-target \
		all
endef

define SMART_ROOM_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/bin-target/motiond \
		$(TARGET_DIR)/usr/bin/motiond

	$(INSTALL) -D -m 0755 $(@D)/bin-target/lightingd \
		$(TARGET_DIR)/usr/bin/lightingd

	$(INSTALL) -D -m 0755 $(@D)/bin-target/temperatured \
		$(TARGET_DIR)/usr/bin/temperatured

	$(INSTALL) -D -m 0644 $(@D)/config/smart_room.conf \
		$(TARGET_DIR)/etc/smart_room.conf
endef

$(eval $(generic-package))
