CC := gcc
CFLAGS := -Wall -Wextra -O2 -pthread -I../uzenet-tunnel

TARGET := uzenet-fatfs-server
SRCS := uzenet-fatfs-server.c ../uzenet-tunnel/uzenet-tunnel.c

.PHONY: all clean install remove uninstall status

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $@ $^

install: all
	@chmod +x install-uzenet-fatfs.sh
	@sudo ./install-uzenet-fatfs.sh

remove: uninstall
uninstall:
	@chmod +x remove-uzenet-fatfs.sh
	@sudo ./remove-uzenet-fatfs.sh

status:
	@chmod +x status-uzenet-fatfs.sh
	@./status-uzenet-fatfs.sh

clean:
	rm -f $(TARGET)
