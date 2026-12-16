# Packaging
Distribute only a single padded `.uze` containing its appended dependency
payload using packrom `dependency=`. No separate runtime SD data files.

# Reproducible release
Use GNUmakefile as the standalone entry point. The original Makefile and
hashed sources intentionally retain the verified compatibility identity.
Do not change the build number or replace the published ROM without rebuilding
and validating it. Preserve notices in the vendored kernel/network/packrom.
