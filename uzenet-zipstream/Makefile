CC := gcc
CFLAGS := -Wall -Wextra -O2 -pthread -I../uzenet-tunnel -I../third_party/miniz
LDLIBS := -lcurl

TARGET := uzenet-zipstream-server
SRCS := uzenet-zipstream-server.c \
	../uzenet-tunnel/uzenet-tunnel.c \
	../third_party/miniz/miniz.c

.PHONY: all test clean install remove uninstall status third_party

all: third_party $(TARGET)

test: all
	python3 tests/test_stream.py

third_party:
	@test -f ../third_party/miniz/miniz.h || { \
		echo "Missing third_party/miniz/miniz.h"; \
		echo "Run: ./third_party/fetch-third-party.sh"; \
		exit 1; \
	}

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDLIBS)

install: all
	@chmod +x install-uzenet-zipstream.sh
	@sudo ./install-uzenet-zipstream.sh

remove: uninstall

uninstall:
	@chmod +x remove-uzenet-zipstream.sh
	@sudo ./remove-uzenet-zipstream.sh

status:
	@chmod +x status-uzenet-zipstream.sh
	@./status-uzenet-zipstream.sh

clean:
	rm -f $(TARGET)
