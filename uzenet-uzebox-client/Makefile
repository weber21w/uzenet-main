.PHONY: all test clean install remove status
UZ_BASE ?= ../client-programs/Joust/kernel

all:
	@echo "[uzenet-uzebox-client] source-only AVR helper; run make test for host regression"

test:
	@mkdir -p build
	@cc -D_GNU_SOURCE -std=c99 -Wall -Wextra -Werror -I. uzenet_boot_client.c tests/test_boot_client.c -o build/test_boot_client
	@build/test_boot_client
	@cc -std=c99 -Wall -Wextra -Werror -I. uzenet_boot_client.c tests/test_boot_cancel.c -o build/test_boot_cancel
	@build/test_boot_cancel
	@cc -std=c99 -Wall -Wextra -Werror -I. uzenet_update.c tests/test_update.c -o build/test_update
	@build/test_update
	@cc -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined unfs_client.c tests/test_unfs_client.c -o build/test_unfs_client
	@build/test_unfs_client
	@python3 tests/test_forbidden_client_strings.py
	@python3 tests/test_rom_identity_contract.py

clean:
	@rm -rf build

install remove status:
	@true
