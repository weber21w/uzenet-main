# Makefile for uzenet-phone (SIP/VoIP.ms <-> UzeNet Voice gateway)

PROJECT  := uzenet-phone-server
CC       ?= gcc
CFLAGS   ?= -O2 -g -Wall -Wextra -pthread

ifneq ($(wildcard /usr/include/sqlite3.h),)
SQLITE_CPPFLAGS := $(shell pkg-config --cflags sqlite3)
SQLITE_LDLIBS   := $(shell pkg-config --libs sqlite3)
else
SQLITE_CPPFLAGS := -I../uzenet-identity/tests/include
SQLITE_LDLIBS   := -l:libsqlite3.so.0
endif

CPPFLAGS ?= $(SQLITE_CPPFLAGS)
LDFLAGS  ?=
LDLIBS   ?= $(SQLITE_LDLIBS) -lcrypto -pthread

SRCS     := uzenet-phone-server.c ../uzenet-audit/native.c
HDRS     := uzenet-phone.h

.PHONY: all clean test install remove uninstall status

all: $(PROJECT)

$(PROJECT): $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ $(SRCS) $(LDFLAGS) $(LDLIBS)

test: $(PROJECT)
	@python3 test_phone_gateway.py

install: all
	@chmod +x install-uzenet-phone.sh
	@sudo ./install-uzenet-phone.sh

remove: uninstall

uninstall:
	@chmod +x remove-uzenet-phone.sh
	@sudo ./remove-uzenet-phone.sh

status:
	@chmod +x status-uzenet-phone.sh
	@./status-uzenet-phone.sh

clean:
	rm -f $(PROJECT) *.o
