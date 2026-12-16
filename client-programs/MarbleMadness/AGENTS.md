# Uzebox packaging

Distribute one padded `MarbleMadness.uze` containing its concatenated asset/data
payload through packrom's `dependency=` support. Runtime installation requires
only that UZE on the SD card. Separate runtime data files are not permitted.

`make` builds the editable sources. `make verify-release` checks byte identity
with the qualified ROM in `release/`. Keep qualification claims tied to their
recorded ROM hash when changing the implementation.
