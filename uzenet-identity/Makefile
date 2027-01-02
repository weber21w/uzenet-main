CC := gcc
CFLAGS := -O2 -Wall -Wextra -pthread
LDLIBS := -lcrypto -lsqlite3

TARGET := uzenet-identity-server
SRCS := uzenet-identity-server.c

.PHONY: all clean test install remove status third_party

all: $(TARGET)

$(TARGET): $(SRCS) uzenet-permissions.h
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

test:
	python3 tests/test_identity.py
	python3 tests/test_identity_robustness.py

clean:
	rm -f $(TARGET)

install: all
	@chmod +x install-uzenet-identity.sh
	@sudo ./install-uzenet-identity.sh

remove:
	@chmod +x remove-uzenet-identity.sh
	@sudo ./remove-uzenet-identity.sh

status:
	@chmod +x status-uzenet-identity.sh
	@./status-uzenet-identity.sh
