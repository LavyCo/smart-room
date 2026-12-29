################################################################################
#
# smart-room
#
################################################################################

SMART_ROOM_VERSION = 0.8.0
SMART_ROOM_SITE = $(abspath $(BR2_EXTERNAL_SMARTROOM_PATH)/..)
SMART_ROOM_SITE_METHOD = local

SMART_ROOM_DEPENDENCIES = libgpiod c-periphery i2c-tools monit dialog ncurses

# Build Smart Room applications
define SMART_ROOM_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -B -C $(@D) \
		CC="$(TARGET_CC)" \
		CFLAGS="$(TARGET_CFLAGS) -Wall -Wextra -Iinclude -DSMART_ROOM_SYSTEM_CONFIG" \
		BIN_DIR=bin-target \
		all
endef

# Install applications and configuration files
define SMART_ROOM_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/bin-target/motiond \
		$(TARGET_DIR)/usr/bin/motiond

	$(INSTALL) -D -m 0755 $(@D)/bin-target/lightingd \
		$(TARGET_DIR)/usr/bin/lightingd

	$(INSTALL) -D -m 0755 $(@D)/bin-target/temperatured \
		$(TARGET_DIR)/usr/bin/temperatured

	$(INSTALL) -D -m 0755 $(@D)/bin-target/smart-room-control \
		$(TARGET_DIR)/usr/bin/smart-room-control

	$(INSTALL) -D -m 0755 $(@D)/scripts/smart-room-ctl \
		$(TARGET_DIR)/usr/bin/smart-room-ctl

	$(INSTALL) -D -m 0755 $(SMART_ROOM_PKGDIR)/smart-room-ui \
		$(TARGET_DIR)/usr/bin/smart-room-ui

	$(INSTALL) -D -m 0644 $(@D)/config/smart_room.conf \
		$(TARGET_DIR)/etc/smart_room.conf

	$(INSTALL) -D -m 0644 $(@D)/config/smart_room.dialogrc \
		$(TARGET_DIR)/etc/smart_room.dialogrc

	$(INSTALL) -D -m 0600 $(SMART_ROOM_PKGDIR)/monitrc \
		$(TARGET_DIR)/etc/monitrc
endef

# Install BusyBox startup scripts
define SMART_ROOM_INSTALL_INIT_SYSV
	$(INSTALL) -D -m 0755 $(SMART_ROOM_PKGDIR)/S39console \
		$(TARGET_DIR)/etc/init.d/S39console

	$(INSTALL) -D -m 0755 $(SMART_ROOM_PKGDIR)/S99monit \
		$(TARGET_DIR)/etc/init.d/S99monit
endef

$(eval $(generic-package))
