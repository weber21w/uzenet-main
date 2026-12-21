PROJECT_ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
PYTHON ?= python3
export AVR_BIN PACKROM MAME

.PHONY: all samsho4 sfa2 assets intro128 clean help
all: samsho4

samsho4:
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/build_samsho4.py"

sfa2:
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/build_default.py"

assets:
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/build_assets.py"

intro128:
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/build_intro128.py"

clean:
	$(RM) "$(PROJECT_ROOT)/default/SAMSHO4.UZE"

help:
	@echo "make: build SAMSHO4.UZE with its appended asset bank"
	@echo "make sfa2: rebuild the inherited Street Fighter Alpha 2 target"
	@echo "Optional overrides: PYTHON, AVR_BIN, PACKROM, MAME"
