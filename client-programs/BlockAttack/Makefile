.DEFAULT_GOAL := all
.PHONY: all offline test
all:
	$(MAKE) -C default -f network.mk
offline:
	$(MAKE) -C default
test:
	sh tests/run_host_tests.sh
	sh tests/run_network_tests.sh
