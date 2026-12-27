# BASE shared PROGMEM text fix

- Moved the named UzeNet/menu PROGMEM strings out of `#if ASTROSTACK_BUILD_EX`.
- BASE and EX now both see `as_text_uzenet`, `as_text_ok`, `as_text_no`, `as_text_yes`, `as_text_bad`, and `as_text_def`.
- EX-only audio/logo resources remain conditional.
- No kernel Mode 3 sprite-warning workaround is included; that warning is intentionally left for a kernel-level fix.
