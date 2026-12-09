# Root Makefile for uzenet-master
#
# Usage:
#	make help
#	make deps
#	make third_party
#	make all
#	make install
#	make remove
#	make status
#	make clean

# Only service directories, not snapshots such as uzenet-radio.before-info.
SERVICE_DIRS := $(foreach d,$(patsubst %/,%,$(sort $(dir $(wildcard uzenet-*/Makefile)))),$(if $(findstring .,$(d)),,$(d)))
# Legacy prototypes and ROM-dependent bots have separate prerequisites.
OPTIONAL_SUBDIRS := uzenet-doom-bots uzenet-emscripten-bridge uzenet-phone uzenet-ssh
WITH_OPTIONAL ?= 0
SUBDIRS_DEFAULT := $(if $(filter 1,$(WITH_OPTIONAL)),$(SERVICE_DIRS),$(filter-out $(OPTIONAL_SUBDIRS),$(SERVICE_DIRS)))
SUBDIRS ?= $(SUBDIRS_DEFAULT)
CONTINUE ?= 0

.PHONY: help dirs deps third_party fixlf all test iso-test clean install remove status

help:
	@echo "Targets:"; \
	echo "  make deps          - install apt deps (sudo)"; \
	echo "  make third_party   - fetch vendored deps (uthash/miniz)"; \
	echo "  make fixlf         - convert CRLF -> LF in repo text files"; \
	echo "  make all           - build supported Linux services"; \
	echo "  make test          - run service tests that exist"; \
	echo "  make iso-test      - test Ubuntu 26.04 UzeNet ISO builder (no ISO download)"; \
	echo "  make install       - install all services (sudo)"; \
	echo "  make remove        - remove/uninstall all services (sudo)"; \
	echo "  make status        - show status for all services"; \
	echo "  make clean         - clean all"; \
	echo ""; \
	echo "Vars:"; \
	echo "  SUBDIRS=...        - restrict to specific dirs"; \
	echo "  WITH_OPTIONAL=1    - include legacy prototypes and ROM-dependent Doom bots"; \
	echo "  CONTINUE=1         - keep going on errors (still exits nonzero)";

dirs:
	@echo "$(SUBDIRS)"

deps:
	@./install-dependencies.sh

third_party:
	@./third_party/fetch-third-party.sh

fixlf:
	@./fix-line-endings.sh

all:
	@set -e; failed=0; \
	for d in $(SUBDIRS); do \
		if [ -f "$$d/Makefile" ]; then \
			echo "[root] $$d: all"; \
			if [ "$(CONTINUE)" = "1" ]; then \
				$(MAKE) -C "$$d" --no-print-directory all || { echo "[root] $$d: all failed"; failed=1; }; \
			else \
				$(MAKE) -C "$$d" --no-print-directory all; \
			fi; \
		fi; \
	done; exit $$failed

test:
	@set -e; failed=0; \
	if [ -f tests/test_build_all_dependencies.py ]; then \
		echo "[root] build-all dependency contract"; \
		python3 tests/test_build_all_dependencies.py; \
	fi; \
	if [ -x tests/test_turnstile_config.sh ]; then \
		echo "[root] installer: Turnstile configuration test"; \
		tests/test_turnstile_config.sh; \
	fi; \
	if [ -f tests/test_maintenance.py ]; then \
		echo "[root] maintenance: backup/restore/integrity test"; \
		python3 tests/test_maintenance.py; \
	fi; \
	if [ -f tests/test_enrollment_lifecycle_install.py ]; then \
		echo "[root] installer: enrollment certificate lifecycle contract"; \
		python3 tests/test_enrollment_lifecycle_install.py; \
	fi; \
	if [ -f tests/test_elo_install.py ]; then \
		echo "[root] installer: per-game Elo service contract"; \
		python3 tests/test_elo_install.py; \
	fi; \
	if [ -f tests/test_firmware_install.py ]; then \
		echo "[root] installer: approved ESP-AT firmware cache contract"; \
		python3 tests/test_firmware_install.py; \
	fi; \
	for d in $(SUBDIRS); do \
		if [ -f "$$d/Makefile" ] && grep -Eq '^test:' "$$d/Makefile"; then \
			echo "[root] $$d: test"; \
			if [ "$(CONTINUE)" = "1" ]; then \
				$(MAKE) -C "$$d" --no-print-directory test || { echo "[root] $$d: test failed"; failed=1; }; \
			else \
				$(MAKE) -C "$$d" --no-print-directory test; \
			fi; \
		fi; \
	done; exit $$failed

iso-test:
	@./iso-builder/test.sh

clean:
	@set -e; \
	for d in $(SUBDIRS); do \
		if [ -f "$$d/Makefile" ]; then \
			echo "[root] $$d: clean"; \
			$(MAKE) -C "$$d" --no-print-directory clean || true; \
		fi; \
	done

install:
	@set -e; \
	for d in $(SUBDIRS); do \
		echo "[root] $$d: install"; \
		$(MAKE) -C "$$d" --no-print-directory install || true; \
	done

remove:
	@set -e; \
	for d in $(SUBDIRS); do \
		echo "[root] $$d: remove"; \
		$(MAKE) -C "$$d" --no-print-directory remove || $(MAKE) -C "$$d" --no-print-directory uninstall || true; \
	done

status:
	@set -e; \
	for d in $(SUBDIRS); do \
		echo "[root] $$d: status"; \
		$(MAKE) -C "$$d" --no-print-directory status || true; \
	done
