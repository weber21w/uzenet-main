CC ?= gcc
CFLAGS ?= -O3 -march=native -Wall -Wextra -std=c99 -fPIC
LDFLAGS ?= -shared -lm

TARGET = uzenettube/libuzenettube.so
SRC = csrc/uzenettube_core.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) $(LDFLAGS)

clean:
	rm -f $(TARGET)

.PHONY: all clean
