CC = $(CROSS_COMPILE)gcc
CFLAGS = -Wall -Wextra -Werror -g -Iinclude

BIN_DIR = bin
SRC_DIR = src
COMMON_SRC = common/logger.c common/config.c common/timing.c
COMMON_HDR = include/logger.h include/config.h include/timing.h

TARGETS = $(BIN_DIR)/motiond \
          $(BIN_DIR)/lightingd \
          $(BIN_DIR)/temperatured

.PHONY: all clean

all: $(TARGETS)

$(BIN_DIR)/%: $(SRC_DIR)/%.c $(COMMON_SRC) $(COMMON_HDR)
	mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(COMMON_SRC) -o $@

clean:
	rm -f $(TARGETS)