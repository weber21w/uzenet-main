# Private emulator fixture

These two adapter sources are the Linux CUzeBox UART adapter used to validate
Joust online scores. They add the score queue/filter and current firmware
cancellation fence to the earlier adapter. They are test support, not a
published emulator update. The portable modules must match custom-firmware.

In a disposable copy of the compatible CUzeBox source, copy these two files
to its root, then run custom-firmware/tools/sync_emulator.py against that copy.
Set FLAG_OPENSSL=1 in Make_config.mk, and rebuild all objects with make clean
and make. TLS must be enabled; a plaintext build cannot exercise the score path.
Run tools/check_joust_scores.py with the resulting binary and source directory.
The fixture is specific to this adapter version; review before porting it to
a different emulator branch. No Joust kernel files are replaced.
