# Frozen Uzenet client dependencies

These four files are the exact client assembly and headers used by Gauntlet
128K development build 7. Their normalized SHA-256 values are pinned in
`../../normal-asm/contract.json`; the normal build checks them before assembly.
They were copied from the maintained Uzenet custom-firmware checkout on
2026-12-20. Keep the assembly contract and runtime in agreement when updating.
This snapshot isolates the cartridge from unrelated firmware changes in the
monorepo. Production endpoint tests can use the main custom-firmware tree.
