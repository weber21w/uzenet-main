CC ?= gcc
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Werror
LDFLAGS ?= -pthread
LDLIBS ?= -lsqlite3
TARGET = uzenet-roms-server
OBJS = uzenet-roms-server.o uzenet-roms-protocol.o
.PHONY: all clean test install remove uninstall status
all: $(TARGET)
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS) $(LDLIBS)
%.o: %.c uzenet-roms-protocol.h
	$(CC) $(CFLAGS) -c $< -o $@
test: $(TARGET)
	python3 tests/test_roms.py
clean:
	rm -f $(TARGET) $(OBJS)

install: all
	@sudo ./install-uzenet-roms.sh

remove: uninstall

uninstall:
	@sudo ./remove-uzenet-roms.sh

status:
	@./status-uzenet-roms.sh
