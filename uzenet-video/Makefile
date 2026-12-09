CC := gcc
PKG_CONFIG := pkg-config

FFMPEG_PKGS := libavformat libavcodec libavutil libswscale libswresample
CFLAGS  := -Wall -Wextra -O2 -pthread $(shell $(PKG_CONFIG) --cflags $(FFMPEG_PKGS))
LDFLAGS := -pthread $(shell $(PKG_CONFIG) --libs $(FFMPEG_PKGS)) -lm

TARGET := uzenet-video
SRCS := uzenet-video.c

.PHONY: all clean install remove uninstall status

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDFLAGS)

install: all
	@chmod +x install-uzenet-video.sh
	@sudo ./install-uzenet-video.sh

remove: uninstall

uninstall:
	@chmod +x remove-uzenet-video.sh
	@sudo ./remove-uzenet-video.sh

status:
	@chmod +x status-uzenet-video.sh
	@./status-uzenet-video.sh

clean:
	rm -f $(TARGET)
