# Uze8Ball source and ROM uploads

- Source changes must build a production ROM and pass `make test` before upload.
- Keep the GitHub Actions workflow for this client enabled. Main-branch source
  pushes must build the `.uze` and update the `uze8ball-latest` release only
  after the build, packaging, memory and host checks pass.
- Distribute one padded `.uze` with its concatenated asset/data payload through
  packrom's `dependency=` support. Never require separate runtime SD data files.
- `make` builds the SPI RAM local/online cartridge. The frozen kernel and packrom
  source are included; do not depend on a sibling development checkout.
- Keep the stable download URL in README.md. Failed or superseded builds must
  leave the last successful ROM available. Keep exact source/hash provenance in
  build.json; automated host checks do not establish hardware/WAN qualification.
