CC := gcc
AR := ar

CFLAGS := -O2 -Wall -Wextra

TARGET := libuzenet-tunnel.a
SRCS := uzenet-tunnel.c
OBJS := $(SRCS:.c=.o)

.PHONY: all clean install remove status

all: $(TARGET)

$(TARGET): $(OBJS)
	$(AR) rcs $@ $^

%.o: %.c uzenet-tunnel.h
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(TARGET) $(OBJS)

install:
	@true

remove:
	@true

status:
	@true
