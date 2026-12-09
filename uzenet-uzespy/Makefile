# Makefile for uzenet-uzespy sidecar

CC ?= gcc

TARGET := uzenet-uzespy
SRCS := uzenet-uzespy.c

CFLAGS ?= -O2 -Wall -Wextra -std=c11
CFLAGS += -I../uzenet-room

LDFLAGS ?=
LDLIBS ?=

.PHONY: all clean install remove uninstall status

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDFLAGS) $(LDLIBS)

install: all
	@chmod +x install-uzenet-uzespy.sh
	@sudo ./install-uzenet-uzespy.sh

remove: uninstall

uninstall:
	@chmod +x remove-uzenet-uzespy.sh
	@sudo ./remove-uzenet-uzespy.sh

status:
	@chmod +x status-uzenet-uzespy.sh
	@./status-uzenet-uzespy.sh

clean:
	rm -f $(TARGET)
