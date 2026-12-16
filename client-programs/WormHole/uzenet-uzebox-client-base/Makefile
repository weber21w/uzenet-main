.PHONY: all test clean install remove status

all:
	@echo "[uzenet-uzebox-client] source-only AVR helper; run make test for host regression"

test:
	@mkdir -p build
	@cc -D_GNU_SOURCE -std=c99 -Wall -Wextra -Werror -I. uzenet_boot_client.c tests/test_boot_client.c -o build/test_boot_client
	@build/test_boot_client
	@python3 tests/test_forbidden_client_strings.py
	@python3 tests/test_rom_identity_contract.py
	@cc -D_GNU_SOURCE -std=c99 -Wall -Wextra -Werror -I. -I../src uzenet_wormhole_transit.c uzenet_wormhole_transport.c ../src/uw_websocket.c ../src/uw_transit.c ../src/uw_secretbox.c ../src/uw_sha256.c ../src/uw_hkdf.c tests/test_wormhole_transit_transport.c -o build/test_wormhole_transit
	@build/test_wormhole_transit
	@cc -D_GNU_SOURCE -std=c99 -Wall -Wextra -Werror -I. -I../src uzenet_wormhole_file_session.c ../src/uw_filexfer_session.c ../src/uw_filexfer.c ../src/uw_sha256.c tests/test_wormhole_file_session.c -o build/test_wormhole_file_session
	@build/test_wormhole_file_session
	@cc -D_GNU_SOURCE -std=c99 -Wall -Wextra -Werror -I. -I../src -c uzenet_wormhole_transport.c -o build/uzenet_wormhole_transport.o
	@cc -D_GNU_SOURCE -std=c99 -Wall -Wextra -Werror -I. -I../src -c uzenet_wormhole_client.c -o build/uzenet_wormhole_client.o
	@cc -D_GNU_SOURCE -std=c99 -Wall -Wextra -Werror -I. -I../src -c uzenet_wormhole_filexfer.c -o build/uzenet_wormhole_filexfer.o
	@cc -D_GNU_SOURCE -std=c99 -Wall -Wextra -Werror -I. -I../src -c uzenet_wormhole_file_session.c -o build/uzenet_wormhole_file_session.o

clean:
	@rm -rf build

install remove status:
	@true
