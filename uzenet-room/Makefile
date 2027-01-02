CC := gcc
CFLAGS := -O2 -Wall -Wextra -pthread -DUZENET_UNFS_ENABLED=1 -DUZENET_SUPPORT_ENABLED=1
LDLIBS := -ldl -lssl -lcrypto -lsqlite3 ../uzenet-audit/native.c

TARGET := uzenet-room-server
IDENTITY := ../uzenet-identity/uzenet-identity-client.c

.PHONY: all test clean install remove status

all: $(TARGET)

test: test-remote-help test-radio-queue test-radio-batch test-tcp-liveness test-slot-reuse test-tls-handshake-deadline test-un-browser test-score-control test-output-rate test-browser-guests test-tls-error-queue test-doom-bots test-waiting-seats test-boot-stream test-boot-tunnel test-boot-exclusive test-install-request test-page-status test-account-timezone
	python3 test_compact_protocol.py
	python3 test_radio_keepalive_contract.py
	python3 test_radio_tunnel_smoke.py
	python3 test_eeprom_matchmaking.py
	python3 test_matchmaking_leave.py
	python3 test_elo_contract.py
	python3 test_elo_e2e.py
	python3 test_certificate_login.py
	python3 test_megabomber_pair_protocol.py
	python3 test_megabomber_multilocal.py
	python3 test_megabomber_stateless_e2e.py

.PHONY: test-boot-stream test-boot-tunnel test-boot-exclusive
.PHONY: test-page-status test-account-timezone
test-page-status:
	python3 tests/test_page_status.py

test-account-timezone:
	python3 tests/test_account_timezone.py

test-install-request:
	python3 tests/test_install_request.py

test-boot-stream:
	python3 tests/test_boot_stream.py

test-boot-tunnel:
	python3 tests/test_boot_tunnel.py

test-boot-exclusive:
	$(CC) $(CFLAGS) -Werror -o /tmp/uzenet-boot-exclusive-test tests/test_boot_exclusive.c $(IDENTITY) $(LDLIBS)
	/tmp/uzenet-boot-exclusive-test
	rm -f /tmp/uzenet-boot-exclusive-test

$(TARGET): uzenet-room-server.c uzenet-room-server.h ../uzenet-audit/native.c ../uzenet-audit/native.h ../uzenet-common/uzenet-preferences.c ../uzenet-common/uzenet-preferences.h
$(TARGET): ../custom-firmware/include/un_snapshot.h ../custom-firmware/include/un_relay.h ../custom-firmware/src/un_relay.c
$(TARGET): ../custom-firmware/server/un_browser.inc
$(TARGET): ../custom-firmware/server/un_room.inc ../custom-firmware/server/un_room_arena.inc ../custom-firmware/include/un_jnb_arena.h
$(TARGET): ../custom-firmware/server/un_room_rejoin.inc
$(TARGET): uzenet_compact_protocol.h $(IDENTITY)
$(TARGET): boot_service.inc boot_install.inc boot_request.inc boot_stream.c boot_stream.h
$(TARGET): ../uzenet-identity/uzenet-identity-client.h
$(TARGET): ../uzenet-identity/uzenet-permissions.h
	$(CC) $(CFLAGS) -o $@ uzenet-room-server.c $(IDENTITY) $(LDLIBS)

install: all
	@chmod +x install-uzenet-room.sh
	@sudo ./install-uzenet-room.sh

remove:
	@chmod +x remove-uzenet-room.sh
	@sudo ./remove-uzenet-room.sh

status:
	@chmod +x status-uzenet-room.sh
	@./status-uzenet-room.sh

clean:
	rm -f $(TARGET)

$(TARGET): ../custom-firmware/include/un_snapshot.h ../custom-firmware/include/un_relay.h ../custom-firmware/src/un_relay.c
$(TARGET): ../custom-firmware/server/un_browser.inc
$(TARGET): ../custom-firmware/server/un_room.inc ../custom-firmware/src/un_relay.c ../custom-firmware/include/un_relay.h
$(TARGET): ../custom-firmware/server/un_room_rate.h
$(TARGET): ../custom-firmware/server/un_room_recovery.inc ../custom-firmware/include/un_recovery.h

.PHONY: rcf1-browser-fixture
rcf1-browser-fixture:
	$(CC) $(CFLAGS) -o /tmp/uzenet-rcf1-browser-fixture rcf1_browser_fixture.c $(IDENTITY) $(LDLIBS)

.PHONY: test-rcf1-recovery
test-rcf1-recovery:
	$(CC) $(CFLAGS) -o /tmp/uzenet-room-rcf1-recovery-test test_rcf1_recovery.c $(IDENTITY) $(LDLIBS)
	/tmp/uzenet-room-rcf1-recovery-test
	rm -f /tmp/uzenet-room-rcf1-recovery-test

.PHONY: test-rcf1-recovery-game
test-rcf1-recovery-game:
	$(CC) $(CFLAGS) -Wno-sign-compare -ffunction-sections -fdata-sections -Wl,--gc-sections -I../custom-firmware/include -I../custom-firmware/client -I../client-programs/RCF1/tools/nes_equiv/shim -I../client-programs/RCF1 -o /tmp/uzenet-room-rcf1-game-test test_rcf1_recovery_game.c ../client-programs/RCF1/rcp_online.c ../client-programs/RCF1/rcf1_netplay.c ../client-programs/RCF1/rcp_series.c ../client-programs/RCF1/rcp_results.c ../client-programs/RCF1/car_physics.c ../client-programs/RCF1/assets/track_surface.c ../custom-firmware/client/un_minimal.c $(addprefix ../custom-firmware/src/un_,wire.c endpoint.c services.c game.c client.c direct.c pace.c oob.c) $(IDENTITY) $(LDLIBS)
	/tmp/uzenet-room-rcf1-game-test
	rm -f /tmp/uzenet-room-rcf1-game-test

.PHONY: test-output-rate
test-output-rate:
	$(CC) $(CFLAGS) -o /tmp/uzenet-room-output-rate-test test_output_rate.c $(IDENTITY) $(LDLIBS)
	/tmp/uzenet-room-output-rate-test
	rm -f /tmp/uzenet-room-output-rate-test

.PHONY: test-browser-guests
test-browser-guests:
	$(CC) $(CFLAGS) -o /tmp/uzenet-room-browser-guests-test test_browser_guests.c $(IDENTITY) $(LDLIBS)
	/tmp/uzenet-room-browser-guests-test
	rm -f /tmp/uzenet-room-browser-guests-test

.PHONY: test-doom-bots test-waiting-seats
test-waiting-seats:
	$(CC) $(CFLAGS) -o /tmp/uzenet-room-waiting-seats-test test_waiting_seats.c $(IDENTITY) $(LDLIBS)
	/tmp/uzenet-room-waiting-seats-test
	rm -f /tmp/uzenet-room-waiting-seats-test

test-doom-bots:
	$(CC) $(CFLAGS) -o /tmp/uzenet-room-doom-bots-test test_doom_bots.c $(IDENTITY) $(LDLIBS)
	/tmp/uzenet-room-doom-bots-test
	rm -f /tmp/uzenet-room-doom-bots-test

.PHONY: test-tls-error-queue
test-tls-error-queue:
	$(CC) $(CFLAGS) -o /tmp/uzenet-room-tls-error-test test_tls_error_queue.c $(IDENTITY) $(LDLIBS)
	@set -e; d=$$(mktemp -d); trap 'rm -rf "$$d"' EXIT; \
	 openssl req -x509 -newkey rsa:2048 -nodes -keyout "$$d/key.pem" -out "$$d/cert.pem" -subj /CN=localhost -days 1 >/dev/null 2>&1; \
	 /tmp/uzenet-room-tls-error-test "$$d/cert.pem" "$$d/key.pem"
	rm -f /tmp/uzenet-room-tls-error-test

$(TARGET): score_control.inc

.PHONY: test-score-control
test-score-control:
	$(CC) -std=gnu11 -O2 -Wall -Wextra -Werror -pthread tests/test_score_control.c -lcrypto -o /tmp/uzenet-score-control-test
	/tmp/uzenet-score-control-test

$(TARGET): ../custom-firmware/server/un_browser.inc ../custom-firmware/include/un_browser.h

.PHONY: test-un-browser
test-un-browser:
	$(CC) $(CFLAGS) -Werror -o /tmp/uzenet-un-browser-test test_un_browser.c $(IDENTITY) $(LDLIBS)
	/tmp/uzenet-un-browser-test
	rm -f /tmp/uzenet-un-browser-test

.PHONY: test-tls-handshake-deadline
test-tls-handshake-deadline:
	python3 tests/test_tls_handshake_deadline.py

.PHONY: test-slot-reuse
test-slot-reuse:
	python3 tests/test_slot_reuse.py

.PHONY: test-tcp-liveness
test-tcp-liveness:
	$(CC) $(CFLAGS) -ffunction-sections -fdata-sections -Wl,--gc-sections -o /tmp/uzenet-room-liveness-test test_tcp_liveness.c $(IDENTITY) $(LDLIBS)
	/tmp/uzenet-room-liveness-test
	rm -f /tmp/uzenet-room-liveness-test

$(TARGET): room_radio_batch.h
$(TARGET): ../uzenet-common/uzenet-radio-refill.h
$(TARGET): room_tunnel_queue.h

.PHONY: test-radio-queue
test-radio-queue:
	$(CC) $(CFLAGS) -Werror -o /tmp/uzenet-room-radio-queue-test tests/test_radio_queue.c $(IDENTITY) $(LDLIBS)
	/tmp/uzenet-room-radio-queue-test
	rm -f /tmp/uzenet-room-radio-queue-test
.PHONY: test-radio-batch
test-radio-batch:
	$(CC) $(CFLAGS) -Werror -o /tmp/uzenet-room-radio-batch-test tests/test_radio_batch.c $(IDENTITY) $(LDLIBS)
	/tmp/uzenet-room-radio-batch-test
	rm -f /tmp/uzenet-room-radio-batch-test

$(TARGET): ../uzenet-unfs/unfs_service.c ../uzenet-unfs/unfs_service.h ../uzenet-common/unfs_protocol.h

.PHONY: test-unfs-queue
test-unfs-queue:
	$(CC) $(CFLAGS) -Werror -o /tmp/uzenet-unfs-queue-test tests/test_unfs_queue.c $(IDENTITY) $(LDLIBS)
	/tmp/uzenet-unfs-queue-test
	rm -f /tmp/uzenet-unfs-queue-test

test: test-unfs-queue

$(TARGET): room_tls_diagnostics.h

$(TARGET): support_service.inc support_store.c support_store.h ../uzenet-common/remote_help.h

.PHONY: test-remote-help
test-remote-help:
	python3 tests/test_remote_help.py

$(TARGET): ../uzenet-unfs/external_client.inc ../uzenet-unfs/unfs_service.c ../uzenet-unfs/unfs_service.h ../uzenet-common/unfs_protocol.h

# Jump'n Bump's native arena module is loaded at startup when enabled.
$(TARGET): ../custom-firmware/server/un_room_arena.inc ../custom-firmware/server/un_browser.inc ../custom-firmware/include/un_jnb_arena.h ../custom-firmware/include/un_snapshot.h

.PHONY: test-jnb-arena
test-jnb-arena:
	$(MAKE) -C ../uzenet-jnb-arena all
	$(CC) $(CFLAGS) -Werror test_jnb_arena.c $(IDENTITY) $(LDLIBS) -o /tmp/uzenet-jnb-arena-test
	/tmp/uzenet-jnb-arena-test $(abspath ../uzenet-jnb-arena/build/jnb-engine.so)
	/tmp/uzenet-jnb-arena-test $(abspath ../uzenet-jnb-arena/build/jnb-engine.so) unavailable

test: test-jnb-arena
