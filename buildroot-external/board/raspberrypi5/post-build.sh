#!/bin/sh

# Smart Room - Configure automatic serial UI startup

set -eu

TARGET_DIR="${1:?Missing Buildroot target directory}"
INITTAB="$TARGET_DIR/etc/inittab"

# Verify installation requirements
test -f "$INITTAB"
test -x "$TARGET_DIR/usr/bin/smart-room-ui"
test -x "$TARGET_DIR/usr/bin/smart-room-ctl"
test -x "$TARGET_DIR/usr/bin/smart-room-control"
test -x "$TARGET_DIR/usr/bin/dialog"

# Add the interface after system initialization
if ! grep -Fqx 'ttyAMA0::wait:/usr/bin/smart-room-ui' "$INITTAB"; then

    sed -i '/^::sysinit:\/etc\/init.d\/rcS$/a\
\
# Start Smart Room UI before login\
ttyAMA0::wait:/usr/bin/smart-room-ui' "$INITTAB"

fi

# Verify exactly one startup entry
test "$(grep -Fxc 'ttyAMA0::wait:/usr/bin/smart-room-ui' "$INITTAB")" -eq 1

echo "Smart Room automatic UI startup configured"