# UNTool rename — 2026-10-21

The active project is `C:/uzenet-master/client-programs/UNTool`, with main source
`UNTool.c`. The older server source-bundle copy is also named
`uzebox-software/UNTool`. The separate original Uzebox demo was not modified.

`EspSetupCfg` is now `Config`; no application-wide `untool_` function or variable
prefix was added. Hardware-specific ESP and UzeNet protocol names remain scoped
to their modules. The existing terminal handoff record format is unchanged.

`make` builds the complete card image `default/UN_TOOL.UZE`. A distribution at
`default/UNTool-SD/UN_TOOL.UZE` is produced by `make sd-release UZCA=...`.
Its fixed size is 8,514,048 bytes, including internal update storage. Firmware validation and terminal boot/return
open **UN_TOOL.UZE**, so keep that filename when copying it to an SD card.
The bundle retains the previous ESP firmware and public trust roots and embeds
the rebuilt UARTCON with the new return filename.

Build rules, packaging, UzeSpy UI/tests, provisioning contract metadata,
enrollment/server/web source text and current documentation use UNTool.
The Room verification probe identifies the utility as the eight-byte
`UNTOOL00`. Enrollment and UART wire protocols are otherwise unchanged.
Historical logs and dated test bundles retain their original names and content.

Validation:

- Main AVR: 61,344 bytes; SRAM headroom: 1,434 bytes.
- UARTCON: 30,000 bytes; SRAM headroom: 1,647 bytes.
- Host suites passed for UNTool, the older source-bundle copy and UzeSpy.
- Provisioning contract, registration UI and installer checks passed.
- Real Packrom packaging matched the independently validated complete bundle.
- Native CUzeboxEX test passed resident firmware CRC validation, UARTCON launch,
  and return to the UNTool menu with the original main program restored.
  Evidence: `C:/uzenet-master/build/untool-console-test/`.

ROM SHA-256:
`b6aea4c59b965fba43e0912553d68b11c36076ec4f24f5a773d0dda49d3ebb30`.

Physical ESP flashing was not repeated for the rename. No live server deployment,
SD drive copy, Git commit or push was performed in this rename task.
