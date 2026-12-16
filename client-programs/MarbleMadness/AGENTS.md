# Uzebox packaging

Distribute one padded `MarbleMadness.uze` containing its concatenated asset/data
payload through packrom's `dependency=` support. Runtime installation requires
only that UZE on the SD card. Separate runtime data files are not permitted.

`make` builds all six course images and the complete campaign UZE.
`make verify` checks the application CRCs, padding and embedded-image table.
Keep qualification claims tied to their recorded ROM hash. A valid package
does not establish complete actor behavior, race completion or frame timing.
