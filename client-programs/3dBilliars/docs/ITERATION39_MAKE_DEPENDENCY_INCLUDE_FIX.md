# Iteration 39: Make dependency include fix

Iteration 38 generated a custom linker script at
`default/dep/uzebox_mode13_linkscript.x`, but the Makefile ended with:

```make
-include $(wildcard dep/*)
```

GNU Make therefore attempted to parse the linker script as Makefile syntax on
the next invocation, producing:

```text
dep/uzebox_mode13_linkscript.x:1: *** missing separator.  Stop.
```

The Makefile now includes only compiler-generated dependency files:

```make
$(shell mkdir -p dep 2>/dev/null)
DEP_FILES := $(wildcard dep/*.d)
-include $(DEP_FILES)
```

The generated linker script remains in `dep/` and is passed only through
`-T $(MODE13_LINKSCRIPT)` during the AVR link.
