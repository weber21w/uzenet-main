# WDEV: the ESP8266 Wi-Fi MAC registers, as `libpp` uses them

What each register does, worked out from how the closed driver reads and writes it. Names in `CAPITALS` come from the driver's own debug strings; everything else is a description, not an official name. "?" marks a guess.

Read any of these on a live console with `AT+SYSREG=0,<addr>`. Reading is harmless. Writing is not: the Wi-Fi interrupt handler owns most of them.

Regenerate the raw list of who touches what with `tools/blob_facts.py LIBDIR --registers libpp`. Registers indexed by queue, key or block-ack slot are computed at run time and do not show up there.

## Link health counters (read-only, best for diagnosing a bad link)

`wdev_dbg_reg` prints these. Nothing in the firmware calls it, but the registers count all the time.

| Address | Name | Rises when |
|---|---|---|
| `0x3FF2017C` | `WDEVRX_CCK_ERRCNT` | 802.11b frame header damaged |
| `0x3FF20180` | `WDEVRX_OFDM_ERRCNT` | 802.11g/n frame header damaged |
| `0x3FF20184` | `WDEVRX_AGC_ERRCNT` | receiver gain did not settle |
| `0x3FF20188` | `WDEVRX_SF_CNT` | |
| `0x3FF2018C` | `WDEVRX_ABORT_CNT` | reception given up |
| `0x3FF20190` | `WDEVRX_FCS_ERRCNT` | frame checksum wrong (interference, weak signal) |
| `0x3FF20194` | `WDEVRX_FIFO_OVFCNT` | receive FIFO overflowed |
| `0x3FF20198` | `WDEVRX_APENTRYBUF_FULLCNT` | |
| `0x3FF2019C` | `WDEVRX_BUF_FULLCNT` | no free receive buffer: **we are too slow** |
| `0x3FF201A0` | `WDEVRX_OTHER_UNICASTCNT` | traffic for other stations: channel is busy |
| `0x3FF201A4` | `WDEVRX_TKIP_ERRCNT` | |
| `0x3FF201A8` | `WDEVRX_SAMEBM_ERRCNT` | |
| `0x3FF201AC` | `WDEVRXACK_INT_CNT` | ACK received |
| `0x3FF201B0` | `WDEVRXRTS_INT_CNT` | RTS received |
| `0x3FF201B4` | `WDEVRXCTS_INT_CNT` | CTS received |
| `0x3FF201B8` | `WDEVRXRIFS_INT_CNT` | |
| `0x3FF201BC` | `WDEVRX_DATASUC_CNT` | good data frame |
| `0x3FF201C0` | `WDEVRX_END_CNT` | any reception ended. `lmac_check_ac` treats a stuck value as a receiver hang |
| `0x3FF20E2C`-`0x3FF20E38` | `WDEVDIAG0`-`3` | internal state |
| `0x3FF201CC`-`0x3FF201D8` | `WDEVDIAG4`-`7` | internal state; `1D0` is polled by `pm_check_mac_idle` |
| `0x3FF20410`-`0x3FF20418` | `WDEVDIAG8`-`10` | internal state |
| `0x3FF20E3C` | `WDEVDIAG11` | internal state |

## Interrupts (the Wi-Fi NMI)

| Address | Use |
|---|---|
| `0x3FF20C18` | Interrupt enable. Normal value `0x2C880300`. `wDev_ProcessFiq` writes 0 on entry and restores it on exit |
| `0x3FF20C1C` | Raw status, polled while a sniffed control frame finishes |
| `0x3FF20C20` | Masked status |
| `0x3FF20C24` | Write 1 to clear |
| `0x3FF00000` | On exit the handler writes 0 and spins until it reads 0, before lowering `NMIIrqIsOn` |

| Status bit | Meaning | Action |
|---:|---|---|
| 2, 3 | Control-frame reception | Sniffer only; masked otherwise |
| 8 | Frames received | Walk the receive ring |
| 19 | Transmission finished | Dispatch on `0x3FF20C84` |
| 9, 23 | Enabled, but nothing handles them | Cleared |
| 20, 28 | Fatal (not in the normal enable mask) | Print file/line, then spin forever until the watchdog resets |
| 26, 27 | MAC timer 1, MAC timer 0 | Call the registered callback |
| 29 | Transmission timed out | Post event 12 to `ppTask` |

## Transmit

Each queue has a 24-byte block that grows **downwards**: subtract `0x18 * queue`.

| Address (queue 0) | Use |
|---|---|
| `0x3FF20DC0` | Backoff count in bits 12-21 |
| `0x3FF20DC4` | Bits 0-17 DMA descriptor address; bits 30-31 start; bit 27 use RTS; bits 21, 22, 24, 25, 28 frame options |
| `0x3FF20DC8` | Bits 0-11 length; bits 12-15 legacy rate; bits 16-23 key index; bit 24 11n frame |
| `0x3FF20DCC` | 11n frames: bits 0-2 MCS, bits 8+ length, bit 31 short guard interval |
| `0x3FF20DD0` | Duration field in bits 16-31 |
| `0x3FF20DD4` | Remaining frame lifetime (units of 1,024 µs) in bits 12-23, never below 10 |

| Address | Use |
|---|---|
| `0x3FF20C84` | Result: bits 8-11 queue, 16-23 error code, 28-31 outcome (0 ok, 1 RTS error, 2 no CTS, 4 error, 5 no ACK) |
| `0x3FF20E04` | If bit 24 is set, bits 16-23 hold the ACK's signal strength |
| `0x3FF20CC0` | Bits 16-27: queues that timed out; cleared by `lmacProcessTxTimeout` |
| `0x3FF20C74` | Bits 30-31 hold all queues while one is stopped, for 34 µs |
| `0x3FF20C70` | Bit 1 pulsed to restart; bits 4-7 set during a full MAC reset |
| `0x3FF20C94` | Bit 0 transmitter enable (cleared in sniffer mode) |
| `0x3FF20400`-`0x3FF2040C` | ACK/response rate tables; `40C` = `0x70B00` forces 6 Mbps ACKs |
| `0x3FF20E44` | **Hardware random number**; low bits pick the backoff |

## Receive

| Address | Use |
|---|---|
| `0x3FF20000` | Receive control; low byte and bit 29 cleared at start |
| `0x3FF20004` | Bit 31: receiver on |
| `0x3FF20008` | Next descriptor for normal frames |
| `0x3FF2000C` | Next descriptor for aggregated/sniffer frames |
| `0x3FF20014` | Last descriptor the hardware finished |
| `0x3FF2001C` | Descriptor in use now |
| `0x3FF20038` | Low byte: type of the control frame being received |
| `0x3FF20080`, `0x3FF2007C` | Start, end of the normal buffer pool |
| `0x3FF20088`, `0x3FF20084` | Start, end of the aggregated pool |
| `0x3FF210FC`, `0x3FF21100` | Time a frame's reception started, ended (µs) |

### Address filters

| Address | Use |
|---|---|
| `0x3FF20C28/2C`, mask `C38/3C` | BSSID for station; bit 16 of the mask's second word enables it |
| `0x3FF20C30/34`, mask `C40/44` | BSSID for soft-AP |
| `0x3FF20C48/4C`, mask `C58/5C` | Our MAC address, station |
| `0x3FF20C50/54`, mask `C60/64` | Our MAC address, soft-AP |
| `0x3FF2006C` | Filter options. Set bits hold frames back: 0-2 are cleared for sniffing, 2 and 10 for ESP-NOW. Bit 4 is set during scans |
| `0x3FF2014C`-`158` minus `0x18 * slot` | Block-ack receive sessions, 8 slots |

## Encryption

25 key slots of 40 bytes at `0x3FF21400`: peer address in 6 bytes, then flags (interface bit 24, key number bits 30-31, cipher bits 18-20), then 32 bytes of key. `0x3FF2080C` has one valid bit per slot. `0x3FF20800` and `0x3FF20804` enable decryption for station and soft-AP. **Keys can be read back, so never publish a dump of this range.**

## Clocks

| Address | Use |
|---|---|
| `0x3FF20C00` | Free-running microseconds: the clock the whole driver uses |
| `0x3FF21004/08` | 64-bit timer behind MAC timer 0; compare value at `109C/A0`, enable at `1098` |
| `0x3FF21048/4C` | 64-bit beacon clock (TSF) for soft-AP, behind MAC timer 1; compare at `10CC/D0`, enable at `10C8` |
| `0x3FF21058`, `105C`, `1060` | Beacon clock control and preset |

## Seen in the code, purpose not worked out

`0x3FF20010`, `0x3FF20178`, `0x3FF20808`, `0x3FF20C14` (sleep and wake), `0x3FF20C68`, `0x3FF20C6C`, `0x3FF20C78`, `0x3FF20C88` (bit 18 set in sniffer mode), `0x3FF20C90`, `0x3FF20DE0` (transmitter stop and sleep), `0x3FF20E08`, `0x3FF21014` (MAC timer 0 setup). `0x3FF2003C` is read by `phy_get_bb_freqoffset`, so it holds the received carrier frequency offset.
