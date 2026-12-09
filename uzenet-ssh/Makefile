CC := gcc
CFLAGS := -Wall -Wextra -O2 -pthread -I../uzenet-tunnel

TARGET := uzenet-ssh-server
SRCS := uzenet-ssh-server.c ../uzenet-tunnel/uzenet-tunnel.c

.PHONY: all clean install remove uninstall status

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $@ $^ -pthread

install: all
	@chmod +x install-uzenet-ssh.sh
	@sudo ./install-uzenet-ssh.sh

remove: uninstall
uninstall:
	@chmod +x remove-uzenet-ssh.sh
	@sudo ./remove-uzenet-ssh.sh

status:
	@chmod +x status-uzenet-ssh.sh
	@./status-uzenet-ssh.sh

clean:
	rm -f $(TARGET)
