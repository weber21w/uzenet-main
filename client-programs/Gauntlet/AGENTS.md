# Uzebox packaging

Always distribute a single padded `.uze` containing its concatenated asset/data
payload using packrom's `dependency=` support. Never require separate runtime
data files on the SD card. Intermediate build files are fine.

The normal 128K runtime is maintained directly in assembly. Do not regenerate
normal-asm/*.S from the C references. Preserve existing encodings and line endings.
See SOURCE_BUILD.md for a clean checkout build using the frozen asset inputs.
