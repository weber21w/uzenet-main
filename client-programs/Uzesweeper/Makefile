.DEFAULT_GOAL := all
.PHONY: all clean test
all:
	$(MAKE) -C default
clean:
	$(MAKE) -C default clean
test: all
	python3 tests/test_board.py
	python3 tests/test_menu_labels.py
	python3 tests/test_network_input.py
	python3 tests/test_network_preview.py
	python3 tests/test_network_rebind.py
	python3 tests/test_network_sync.py
	python3 tests/test_network_latejoin.py
	python3 tools/check_pce_cycles.py
	node tests/test_browser_status.js
	python3 tests/test_package.py
