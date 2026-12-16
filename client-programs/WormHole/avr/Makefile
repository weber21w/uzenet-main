# Standalone AVR compile/size probe for the core protocol objects. This does not link a
# ROM and therefore does not require an Uzebox checkout, only avr-gcc/avr-libc.
CC = avr-gcc
SIZE = avr-size
MCU ?= atmega644
CFLAGS ?= -mmcu=$(MCU) -DF_CPU=28636360UL -Os -std=gnu99 -Wall -Wextra \
          -ffunction-sections -fdata-sections -fstack-usage -I..
OBJS = uw_ed25519.o uw_spake2.o uw_sha256.o uw_hkdf.o uw_entropy.o uw_secretbox.o uw_wormhole_crypto.o \
       uw_websocket.o uw_rendezvous.o uw_mailbox_handshake.o uw_transit.o uw_filexfer.o uw_filexfer_session.o

.PHONY: all size stack unresolved clean
all: $(OBJS) size stack unresolved

%.o: ../%.c
	$(CC) $(CFLAGS) -c $< -o $@

size: $(OBJS)
	@echo "--- AVR object sizes (pre-link; final gc may be smaller) ---"
	$(SIZE) -A $(OBJS)

stack: $(OBJS)
	@echo "--- compiler stack-usage reports ---"
	@cat *.su 2>/dev/null | sort -t$$'\\t' -k2,2nr || true

unresolved: $(OBJS)
	@echo "--- expected unresolved platform/libc symbols in object-only probe ---"
	@avr-nm -u $(OBJS) | sort -u || true

clean:
	rm -f $(OBJS) *.su
