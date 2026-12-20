# Makefile for uzenet-lichess

PROJECT	 := uzenet-lichess
CC	 ?= gcc

CFLAGS	 ?= -O2 -g -Wall -Wextra -pthread
ifneq ($(wildcard /usr/include/sqlite3.h),)
SQLITE_CPPFLAGS := $(shell pkg-config --cflags sqlite3)
SQLITE_LDLIBS   := $(shell pkg-config --libs sqlite3)
else
SQLITE_CPPFLAGS := -I../uzenet-identity/tests/include
SQLITE_LDLIBS   := -l:libsqlite3.so.0
endif
CPPFLAGS ?= $(SQLITE_CPPFLAGS)
LDFLAGS	 ?=
LDLIBS	 ?= -lcurl $(SQLITE_LDLIBS) -lcrypto -pthread

SRCS	 := uzenet-lichess.c ../uzenet-audit/native.c
HDRS	 := uzenet-lichess.h

.PHONY: all clean test install remove uninstall status

all: $(PROJECT)

test: $(PROJECT)
	@python3 test_lichess_sidecar.py
	@python3 test_guest_ai.py
	@python3 test_direct_challenge.py

$(PROJECT): $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ $(SRCS) $(LDFLAGS) $(LDLIBS)

install: all
	@chmod +x install-uzenet-lichess.sh
	@sudo ./install-uzenet-lichess.sh

remove: uninstall

uninstall:
	@chmod +x remove-uzenet-lichess.sh
	@sudo ./remove-uzenet-lichess.sh

status:
	@chmod +x status-uzenet-lichess.sh
	@./status-uzenet-lichess.sh

clean:
	rm -f $(PROJECT) *.o
