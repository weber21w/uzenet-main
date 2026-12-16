CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -std=c99
ROOT = ..
I = -I$(ROOT)

.PHONY: test clean uzenet external

test: test_spake2_workspace test_crypto test_entropy test_spake2 test_secretbox test_wormhole_crypto \
      test_transit test_filexfer test_filexfer_session test_websocket test_rendezvous
	./test_crypto
	./test_entropy
	./test_spake2
	./test_spake2_workspace
	./test_secretbox
	./test_wormhole_crypto
	./test_transit
	./test_filexfer
	./test_filexfer_session
	./test_websocket
	./test_rendezvous
	python3 test_reference.py
	$(MAKE) uzenet
	$(MAKE) external

uzenet:
	$(CC) -D_GNU_SOURCE $(CFLAGS) -Werror $(I) $(ROOT)/uzenet_boot_client.c uzenet/test_boot_client.c -o test_uzenet_boot
	./test_uzenet_boot
	python3 uzenet/test_forbidden_client_strings.py
	python3 uzenet/test_rom_identity_contract.py
	$(CC) -D_GNU_SOURCE $(CFLAGS) -Werror $(I) $(ROOT)/uzenet_wormhole_transit.c $(ROOT)/uzenet_wormhole_transport.c \
		$(ROOT)/uw_websocket.c $(ROOT)/uw_transit.c $(ROOT)/uw_secretbox.c $(ROOT)/uw_sha256.c $(ROOT)/uw_hkdf.c \
		uzenet/test_wormhole_transit_transport.c -o test_uzenet_transit
	./test_uzenet_transit
	$(CC) -D_GNU_SOURCE $(CFLAGS) -Werror $(I) $(ROOT)/uzenet_wormhole_file_session.c $(ROOT)/uw_filexfer_session.c \
		$(ROOT)/uw_filexfer.c $(ROOT)/uw_sha256.c uzenet/test_wormhole_file_session.c -o test_uzenet_file_session
	./test_uzenet_file_session
	$(CC) $(CFLAGS) -Werror $(I) $(ROOT)/uzenet_wormhole_filexfer.c $(ROOT)/uw_filexfer.c $(ROOT)/uw_sha256.c uzenet/test_wormhole_filexfer.c -o test_uzenet_filexfer
	./test_uzenet_filexfer

%: %.c
	@true

test_crypto: test_crypto.c $(ROOT)/uw_sha256.c $(ROOT)/uw_hkdf.c
	$(CC) $(CFLAGS) $(I) $^ -o $@
test_entropy: test_entropy.c $(ROOT)/uw_entropy.c $(ROOT)/uw_sha256.c $(ROOT)/uw_hkdf.c
	$(CC) $(CFLAGS) $(I) $^ -o $@
test_spake2: test_spake2.c $(ROOT)/uw_spake2.c $(ROOT)/uw_ed25519.c $(ROOT)/uw_sha256.c $(ROOT)/uw_hkdf.c
	$(CC) $(CFLAGS) $(I) $^ -o $@
test_secretbox: test_secretbox.c $(ROOT)/uw_secretbox.c
	$(CC) $(CFLAGS) $(I) $^ -o $@
test_wormhole_crypto: test_wormhole_crypto.c $(ROOT)/uw_wormhole_crypto.c $(ROOT)/uw_secretbox.c $(ROOT)/uw_spake2.c $(ROOT)/uw_ed25519.c $(ROOT)/uw_sha256.c $(ROOT)/uw_hkdf.c
	$(CC) $(CFLAGS) $(I) $^ -o $@
test_transit: test_transit.c $(ROOT)/uw_transit.c $(ROOT)/uw_secretbox.c $(ROOT)/uw_sha256.c $(ROOT)/uw_hkdf.c
	$(CC) $(CFLAGS) $(I) $^ -o $@
test_filexfer: test_filexfer.c $(ROOT)/uw_filexfer.c $(ROOT)/uw_sha256.c
	$(CC) $(CFLAGS) $(I) $^ -o $@
test_filexfer_session: test_filexfer_session.c $(ROOT)/uw_filexfer_session.c $(ROOT)/uw_filexfer.c $(ROOT)/uw_sha256.c
	$(CC) $(CFLAGS) $(I) $^ -o $@
test_websocket: test_websocket.c $(ROOT)/uw_websocket.c
	$(CC) $(CFLAGS) $(I) $^ -o $@
test_rendezvous: test_rendezvous.c $(ROOT)/uw_rendezvous.c
	$(CC) $(CFLAGS) $(I) $^ -o $@

clean:
	rm -f test_external test_spake2_workspace test_crypto test_entropy test_spake2 test_secretbox test_wormhole_crypto \
		test_transit test_filexfer test_filexfer_session test_websocket test_rendezvous \
		test_uzenet_boot test_uzenet_transit test_uzenet_file_session test_uzenet_filexfer

test_spake2_workspace: test_spake2.c crypto_workspace.c $(ROOT)/uw_spake2.c $(ROOT)/uw_ed25519.c $(ROOT)/uw_sha256.c $(ROOT)/uw_hkdf.c
	$(CC) $(CFLAGS) -DUW_CRYPTO_WORKSPACE $(I) $^ -o $@

external:
	$(CC) -D_GNU_SOURCE $(CFLAGS) -Werror -DUW_EXTERNAL_STORE $(I) $(ROOT)/uzenet_wormhole_transit.c $(ROOT)/uzenet_wormhole_transport.c \
		$(ROOT)/uzenet_wormhole_filexfer.c $(ROOT)/uw_filexfer.c $(ROOT)/uw_websocket.c $(ROOT)/uw_transit.c $(ROOT)/uw_secretbox.c \
		$(ROOT)/uw_sha256.c $(ROOT)/uw_hkdf.c store_memory.c uzenet/test_wormhole_transit_transport.c -o test_external
	./test_external
