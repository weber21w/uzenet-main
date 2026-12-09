# Makefile for uzenet-sim

CC     := gcc
CFLAGS := -O2 -Wall
TARGET := uzenet-sim-server

.PHONY: all clean install remove status test test-first-run test-uzespy

all: $(TARGET)

$(TARGET): uzenet-sim-server.c
	$(CC) $(CFLAGS) -o $@ $<

install: all
	@echo "→ Invoking install script"
	@chmod +x install-uzenet-sim.sh
	@sudo ./install-uzenet-sim.sh

remove:
	@echo "→ Invoking remove script"
	@chmod +x remove-uzenet-sim.sh
	@sudo ./remove-uzenet-sim.sh

status:
	@echo "→ Invoking status script"
	@chmod +x status-uzenet-sim.sh
	@./status-uzenet-sim.sh

clean:
	@echo "→ Cleaning up"
	@rm -f $(TARGET)

# Full software-only certificate/Room/updater/Radio flow.
test-uzespy:
	sh ./run-uzespy-integration-tests.sh


# Fresh-account invitation -> certificate -> Room -> Radio factory defaults.
test-first-run:
	python3 ./test_invite_first_run_e2e.py

# All software-only full-stack client flows.
test: test-first-run test-uzespy
