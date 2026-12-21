.PHONY: all trace check inspect
PYTHON ?= python
all:
	$(PYTHON) ../tools/build.py
trace:
	$(PYTHON) ../tools/trace_audio.py
check: all trace
	$(PYTHON) ../tools/check.py
inspect:
	$(PYTHON) ../tools/inspect_rom.py
