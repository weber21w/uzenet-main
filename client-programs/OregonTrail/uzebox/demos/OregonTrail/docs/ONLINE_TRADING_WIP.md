# Resident online trading

The formerly unlinked exchange core is now integrated into the resident journey
menu, protocol-2 transport mailbox, and startup recovery. The release remains one
padded UZE. See [Uzenet setup and trading](UZENET.md) for controls, the persistent
server database, the decision protocol and recovery behavior.

Validation is recorded in `tests/results/exchange_emulator.json`,
`exchange_journal.json`, and `online_trades_server.json`. Ordinary exchanges use
no MCU flash programming. Internal EEPROM writes occur for confirmed recovery
snapshots and receipt clearing. Both players must confirm the immutable exchange.
