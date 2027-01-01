# `libphy.a`: every function

One line for each of the 271 functions, static ones included. How the radio code behaves as a whole is in [libphy.md](libphy.md); this page is for looking up a name you met in a crash dump, a map file or a call.

- **†** means the function is not in our firmware.
- "Called by" covers the eight closed libraries, the open SDK, ESP-AT and our own firmware. "nothing" means no caller in any of them.
- Many calls go through a **function table** with 70 places. "Table slot 39: ..." lists who calls through place 39. "Not used" means the place is filled but nobody calls it.
- **Init byte** is a byte of the PHY init data that the SDK passes at start, counted from 0.
- `rom_` in a name does **not** mean mask ROM: all of this is in the library. `ram_` marks a newer version of a `rom_` function.

## Bugs and surprises: in our firmware

All read from the release library, none tried on a console. *(derived)* marks an effect worked out from the code.

| Function | Problem | What to do |
|---|---|---|
| `tx_atten_set_interp`, `get_fcc_1m2m_pwr_offset` | The power limits for the edges of the band, init bytes 74 to 77, **do nothing in normal use**. They count only in the continuous-transmit test. Channels 1 and 11 get full power | Set a lower maximum with `AT+RFPOWER` if you need one |
| `set_most_pwr_reg`, `phy_set_most_tpw` | Below the lowest power level (14 dBm) the maximum is rounded down to 12, 8, 6, 3, 0, -3 or -9 dBm *(derived)*, and power tracking stops. `AT+RFPOWER=40` asks for 10 dBm and gets 8 | Use 56 (14 dBm) or more |
| `set_most_pwr_reg` | In low-power mode (init byte 93) the maximum is ignored | Leave byte 93 at 0 |
| `rc_cal`, `txiq_cover`, `ram_rxiq_cover_mg_mp` | A failed calibration only sets a flag, which **nothing reads**. The bad values are used | None |
| `register_chipv6_phy_init_param` | Keeps a pointer to init bytes 2 to 16, but the SDK frees that buffer after the first start. A second Wi-Fi start that has to rebuild the receiver gain table reads **freed memory** *(derived)*. That needs damaged or missing stored results | Start Wi-Fi once. Our firmware does |
| `register_chipv6_phy` | Always returns 0, whatever failed | Do not rely on the result |
| `pm_goto_sleep` | Refuses to sleep while a periodic calibration is half due and the sleep is longer than 5,000 ticks, about 30 ms *(derived)*. The SDK ignores that and still moves its clocks forward by the whole sleep, so **time jumps ahead** *(derived)* | Do not use `AT+SLEEP=1` in a game |
| `pm_rtc_clock_cali` | Throws a new measurement away if it is more than about 2 % off the stored one. A wrong first value, or a bigger drift, **stays until a restart** *(derived)* | Matters only for light and deep sleep |
| `phy_gpio_cfg`, `pm_set_sleep_btco`, `pm_set_wakeup_btco` | Init byte 51 = 1, 3, 4 or 5 takes the **UART0 receive pin** and GPIO0, and at the first start also GPIO13 and GPIO14. Byte 53 = 2 takes the UART0 receive pin, 3 takes GPIO0 | Leave both at 0 |
| `chip_v6_set_chan`, `phy_change_channel` | In modem sleep it prints a message and does nothing. **The caller is told it worked** | Wake the radio first |
| `ram_set_channel_freq` | Any channel number outside 1 to 13 is tuned to 2,484 MHz, the frequency of channel 14 | Check the number first |
| `wait_rfpll_cal_end` | Without a lock after 2 ms it prints an error and goes on as if tuned | None |
| `chip_60_set_channel` | If the tuning value is once the same at both ends of the band, it takes that as a sign of a lost lock. From then on every tune starts from a fixed value, until a restart | None |
| `pm_check_mac_idle` | Gives up after about 10 ms and says nothing. The radio is stopped even if a frame is still on its way *(derived)* | None |
| `rom_i2c_writeReg_Mask` | Reads, then writes. A task or interrupt that changes the same register in between **loses its change** | Use analog registers from one task only |
| `rom_i2c_writeReg`, `rom_i2c_readReg` | Wait for the bus without a time limit, **with interrupts masked** | None. More such waits are in [libphy.md](libphy.md) |
| `low_power_set` | With 0 it returns at once. So it cannot switch low-power mode off again | Restart |
| `phy_get_most_tpw` | Before a maximum is set it returns init byte 34, later the limit in use. This can be less than what you asked for | Expect a different number |
| `phy_enable_agc`, `phy_disable_agc` | Switch **carrier sense**, not gain control | Mind the name |
| `ram_tx_mac_disable`, `ram_tx_mac_enable` | Empty. They do not stop or start the transmitter | Mind the name |

## Bugs and surprises: in parts we leave out

| Function | Problem |
|---|---|
| `phy_get_vdd33` † | With init byte 107 set to anything but 255 it returns 0xFFFF, and still stops the radio for a moment. Ours is 33 |
| `test_tout` †, `phy_adc_read_fast` † | The opposite: they return 0xFFFF if byte 107 is 255 |
| `chan14_mic_enable` † | Turning it off before it was ever on sets the maximum to **19.5 dBm** |
| `chan14_mic_enable` † | Saves the old maximum only the first time. While it is on, every channel change overwrites a maximum set later |
| `sdt_on_noise_start` † | Waits without a time limit for a word in memory to reach a given value |
| `pm_rtc2usec` † | Overflows after 1.05 s *(derived)* |
| `set_cca` † | `set_cca(0, x)` ignores `x` |

## Init bytes

What the library does with the 128 bytes of `phy_init_data.h`. "Ours" is the value in our firmware. Bytes not listed are not read by the library, or have no effect.

| Byte | Ours | Meaning |
|---:|---|---|
| 2 to 16 | 4, 2, 5, 5, 5, 2, 5, 0, 4, 5, 5, 4, 5, 5, 4 | Steps of the receiver gain table |
| 17 to 22 | -2, -3, -1, -16, -16, -16 | Receiver level correction at three points of the band |
| 26, 68, 27 | 225, 0, 10 | First interference: harmonics of (byte 26 + 256 × byte 68) / byte 27 MHz. Ours: 22.5 MHz |
| 28, 29 | 255, 255 | Channels to which that applies, one bit each |
| 64, 69, 65 | 225, 0, 10 | Second interference, in the same form |
| 66, 67 | 0, 0 | Its channels |
| 70 to 73 | 0 | Two fixed interference frequencies, in 1/10 MHz above 2,400 MHz |
| 30 to 33 | -8, 0, -8, -8 | Lowest level number allowed on channels 1, 11, 13 and 14. Only if byte 78 is 2 |
| 34 to 39 | 82, 78, 74, 68, 64, 56 | The six power levels in 1/4 dBm: 20.5, 19.5, 18.5, 17, 16 and 14 dBm |
| 40 to 47 | 0, 0, 1, 1, 2, 3, 4, 5 | Level number for 6 and 9, 12, 18, 24, 36, 48, 54 Mbit/s, and for MCS 0 to 7 |
| 48 | 1 | Crystal: 0 = 40 MHz, 1 = 26 MHz, 2 = 24 MHz |
| 51, 52, 53 | 0 | Bluetooth coexistence and antenna pins. **Leave at 0**, see above |
| 74 | 1 | Limits at the edges of the band: 0 = fixed ones, otherwise bytes 75 and 76. **Only in the transmit test**, see above |
| 75, 76 | 147, 67 | Lower and upper edge: level number in bits 0 to 3, number of channels in bits 4 to 6. Bit 7 of byte 76 makes the limit slope at **both** edges; in byte 75 it does nothing |
| 77 | 0 | Extra step for two 802.11b rates: bits 0 to 3 below channel 7, the others from channel 7 up |
| 78 | 0 | 1 = continuous-transmit test, 2 = use bytes 30 to 33 |
| 84, 88 | 0, 0 | Carrier sense threshold. Used only if byte 88 is 3 or 4 |
| 93, 94, 95 | 0 | Low-power mode, its gain step and its attenuation. Also stops power tracking |
| 96, 97, 98 | 0 | With byte 96 set, 802.11b gets its own level numbers |
| 99 | 0 | Bit 0 stops all power tracking. Bit 1 stops only the periodic calibration |
| 100 | 0 | When to set up the clock source again after light sleep |
| 107 | 33 | Supply voltage: 18 to 36 = in 1/10 V, 255 = measure it, others = no correction |
| 108 | 0 | How many wake-ups from deep sleep may skip the calibration |
| 109, 110, 111 | 0 | Another frequency for channel 14 |
| 112, 113 | 0 | Fixed frequency correction, at most -78 kHz |
| 114 | 1 | How much to calibrate at start. The SDK normally overrides it |

Two traps: with bit 7 of byte 76 set, the upper edge uses the width of the **lower** edge in its sum. And for bytes 30 to 33, numbers above 5 and negative ones count as 0.

## RTC memory

| Address | Content |
|---|---|
| `0x60001000` to `0x6000105F` | Calibration results |
| `0x60001060`, `0x60001064` | Identity of the chip they belong to |
| `0x60001068` | Checksum over the words before it |
| `0x6000106C` | What to do after deep sleep, and how often it was done |
| `0x6000107C` | Upper half: version number 1163 |

Memory for programs starts at `0x60001200`, so it does not collide.

## Functions our firmware replaces

| Function | Our version |
|---|---|
| `phy_wakeup_rf` | `un_uart0_fast.S`: calls the original, but lets the UART0 interrupt through while it runs |

## The operation table (`phy.o`)

The rest of the firmware reaches the radio through `esp_phyops`, a table of eight operations. These functions only look up an entry and call it.

| Function | What it does | Called by |
|---|---|---|
| `register_phy_ops` | Stores the operation table and runs `phy_init`. | `register_chipv6_phy` |
| `register_get_phy_addr` | Stores the table and nothing else. Used when the chip wakes with the radio off. | `reduce_current_init` |
| `phy_init` | Starts the RF part, then the baseband. | `register_phy_ops` |
| `rf_init` † | Starts only the RF part. | nothing |
| `bb_init` † | Starts only the baseband. | nothing |
| `phy_initialize_bb` † | Same as `bb_init`. | nothing |
| `phy_change_channel` | Sets the channel by its frequency in MHz. Always returns 0, even if nothing was changed, see above. | `chm_set_current_channel` |
| `RFChannelSel` † | Sets the channel by its number. | nothing |
| `phy_delete_channel` † | Calls an entry that does nothing on this chip. | nothing |
| `phy_set_sense` † | Calls an entry that does nothing on this chip. | nothing |
| `phy_enable_agc` | Turns **carrier sense** on. It has nothing to do with gain control. | `esp_wifi_init_internal` |
| `phy_disable_agc` | Turns carrier sense off. | SDK `phy_init.c` |
| `phy_get_mactime` † | Reads the microsecond counter of the Wi-Fi hardware (`0x3FF20C00`). | nothing |

## Start, stop and stored calibration (`phy_chip_v6.o`)

The results of every calibration are kept in one block of RAM, with a flag for each finished step. A copy in RTC memory survives deep sleep, and the SDK keeps another one in flash.

| Function | What it does | Called by |
|---|---|---|
| `register_chipv6_phy` | The whole PHY start. Loads the settings, decides which stored results are still good, runs the rest, and writes the new results back into the caller's 256 bytes from byte 128 on. Later calls keep the results in RAM and return to the old channel. **Always returns 0.** | SDK `phy_init.c` |
| `register_chipv6_phy_init_param` | Unpacks the init bytes, see the table above. **Keeps a pointer into the caller's buffer**, see above. | `register_chipv6_phy`, `rtc_init_clk` |
| `chip_v6_initialize_bb` | Runs all baseband calibrations in order, or takes the stored results, and applies them. | operation table: `bb_init`, `phy_init`, `phy_initialize_bb` |
| `phy_wakeup_rf` | Turns the RF part on again after modem sleep: power, synthesizer, filters and gains, all from stored values. Other interrupts are masked for about 234 µs, see [libphy.md](libphy.md). Our firmware keeps UART0 alive during it. | `pm_wakeup_init` |
| `phy_close_rf` | Stops the MAC and switches the RF part off. This is modem sleep. | `wifi_pm_close_rf` |
| `reduce_current_init` | Start after deep sleep with the radio left off. | `register_chipv6_phy` |
| `bbpll_cal` | Calibrates the 160 MHz clock source again. The CPU runs at 80 MHz meanwhile: 1 ms with argument 1, 100 µs with 0. | `chip_v6_set_chan`, `esp_restart`, `periodic_cal_top` |
| `periodic_cal_top` | Called when TX power has drifted by 2 dB. Every second call stops the radio, runs `bbpll_cal` and `periodic_cal`, and starts the radio again. | `tx_pwctrl_background` |
| `periodic_cal` | Repeats the TX offset calibration and saves the result. **Ignores its argument.** | `periodic_cal_top`, `pm_wakeup_init` |
| `phy_bb_rx_cfg` | Writes the fixed settings of the baseband receiver. | `chip_v6_initialize_bb` |
| `phy_pbus_soc_cfg` | Writes the fixed settings of the analog test bus. | `chip_v6_initialize_bb` |
| `phy_gpio_cfg` | First start only. Hands pins to Bluetooth coexistence or an antenna switch if init byte 51 or 53 asks for it. **Can take the UART0 receive pin**, see above. | `register_chipv6_phy` |
| `ant_switch_init` | Writes the antenna switch table for init bytes 51 and 53, and a few fixed carrier sense settings. | `register_chipv6_phy` |
| `set_dpd_bypass` | Sets one analog bit. Going by the name, it bypasses the predistortion of the transmitter. | `chip_v6_initialize_bb` |
| `phy_get_romfunc_addr` | Empty. | `rtc_init_clk` |
| `rtc_mem_backup` | Copies a piece of the results to RTC memory. Returns where the next piece goes. | `noise_check_loop`, `periodic_cal`, `register_chipv6_phy` and 1 more |
| `rtc_mem_recovery` | Copies a piece back from RTC memory. | `register_chipv6_phy` |
| `rtc_mem_check` | Writes the checksum over `0x60001000` to `0x60001067`, or checks it. | `deep_sleep_set_option`, `register_chipv6_phy` |
| `write_data_to_rtc` | Copies 128 bytes of stored results from the caller into RTC memory. | `register_chipv6_phy`; SDK `phy_init.c` |
| `get_data_from_rtc` | Copies 128 bytes from RTC memory to the caller, who saves them in flash. | `register_chipv6_phy`; SDK `phy_init.c` |
| `phy_check_data_table` | Writes or checks the checksum of a table. When checking, **1 means bad**. | `register_chipv6_phy`; SDK `phy_init.c` |
| `phy_set_powerup_option` | Stores how much to calibrate at the next start: 0 and 1 reuse little, 2 reuses everything, 3 and above reuse nothing. | SDK `phy_init.c` |
| `phy_afterwake_set_rfoption` | Stores what the radio does after the next deep sleep. | SDK `phy_init.c`, `esp_wifi.c` |
| `deep_sleep_set_option` | The same, and renews the RTC checksum. | `system_deep_sleep_instant` |
| `phy_version_print` | Prints the version line: 1163.0, built on 24 June 2020. | `register_chipv6_phy` |

## Channel and interference (`phy_chip_v6.o`)

Strong harmonics of the crystal fall into some channels. The chip filters one of them out.

| Function | What it does | Called by |
|---|---|---|
| `chip_v6_set_chanfreq` | Turns a frequency into a channel number and calls `chip_v6_set_chan`. Always returns 0. | operation table: `phy_change_channel` |
| `chip_v6_set_chan_misc` | Per-channel settings after tuning: TX capacitor, TX power, receiver level, interference filter and noise limit. Waits 30 µs. | `chip_v6_set_chan` |
| `chip_v6_set_chan_rx_cmp` | Receiver level correction for the channel, interpolated between three points of the band. | `chip_v6_rxmax_ext_dig` |
| `phy_dig_spur_set` | Picks the interfering harmonic for this channel, from init bytes 26 to 29 and 64 to 73 or from the crystal, and programs the filter. | `chip_60_set_channel` |
| `phy_dig_spur_prot` | Marks the subcarriers next to that harmonic. The receiver probably trusts them less. | `chip_60_set_channel` |
| `dig_11b_filt_sel` | Selects one of three 802.11b transmit filters, or none. | `chan14_mic_cfg`, `phy_bb_rx_cfg` |
| `chan14_mic_cfg` | Switches the channel 14 rules for Japan on or off: another filter and another maximum power. | `chan14_mic_enable`, `chip_v6_set_chan` |
| `chan14_mic_enable` † | Turns those rules on and sets their maximum power, at most 13 dBm. **Has traps**, see above. | nothing |

## Receiver and noise (`phy_chip_v6.o`)

Noise values are in 1/4 dBm *(derived)*.

| Function | What it does | Called by |
|---|---|---|
| `set_rx_gain_testchip_50` | Builds the receiver gain table, or takes the stored one if its checksum is good, and loads it into the chip. | `phy_bb_rx_cfg` |
| `gen_rx_gain_table` | Works out the gain steps from init bytes 2 to 16. | `phy_bb_rx_cfg` |
| `set_rx_gain_cal_iq` | Receiver offset and IQ calibration for the steps of that table. | `set_rx_gain_testchip_50` |
| `set_cal_rxdc` | Puts the stored receiver offsets for one gain code on the test bus. | `set_rx_gain_cal_iq` |
| `pbus_set_rxbbgain` † | Sets the baseband gain through the test bus. | nothing |
| `sleep_set_rxpbus` | Switches the receiver's test bus lines for sleep or for work. Waits 1 µs. | `phy_close_rf`, `phy_wakeup_rf`, `pm_wakeup_init` and 1 more |
| `phy_after_init_enrx` | Restarts the automatic gain control. Waits 2 × 5 µs. | `chip_v6_set_chan` |
| `phy_set_rx11b_reg` | Changes one 802.11b receiver setting for the Wi-Fi mode. What it does exactly is not known. | `wifi_mode_set` |
| `chip_v6_rxmax_ext` | Changes how strong a signal the receiver accepts. Calls the next function and `chip_v6_rxmax_ext_ana`. | `chip_v6_set_chan_misc`, `chip_v6_set_chan_wakeup_exit`, `sta_input` |
| `chip_v6_rxmax_ext_dig` | Digital half of that. | `chip_v6_rxmax_ext`, `phy_bb_rx_cfg` |
| `start_dig_rx` | Starts the digital receiver and restores one setting. | `chip_v6_set_chan` |
| `stop_dig_rx` | Stops it and returns the old setting. | `chip_v6_set_chan` |
| `noise_init` | Measures the noise on channels 1, 6, 11 and 14 and keeps the lowest value. About 123 ms at most *(derived)*. Skipped with good stored results. | `chip_v6_initialize_bb` |
| `do_noisefloor` | One noise measurement with a time limit. Returns 1 if it ran out. | `noise_init` |
| `ram_start_noisefloor` | Starts a measurement. Does nothing while another one runs. | table slot 25: `do_noisefloor`, `noise_check_loop`, `sdt_on_noise_start` |
| `ram_get_noisefloor` | Reads the last result. | table slot 10: `get_noisefloor_sat`, `noise_check_loop` |
| `get_noisefloor_sat` | Reads it, limited to -98 to -85 dBm *(derived)*. | `noise_init` |
| `ram_set_noise_floor` | Sets the noise limit in the chip. | table slot 22: `chip_v6_set_chan_misc`, `chip_v6_set_chan_wakeup_exit`, `noise_check_loop` and 1 more |
| `noise_check_loop` | Takes one result, smooths it, adjusts the limit and starts the next measurement. Never waits. | the 100 ms check in `libpp`, `pm_set_sleep_mode`, `wifi_pm_open_rf` |
| `read_hw_noisefloor` | Reads the noise value that the receiver keeps by itself. | the 100 ms check in `libpp`, receive bookkeeping in `libpp`, `phy_debug_print` |
| `get_adc_rand` | Makes a random number from 8 readings of receiver noise. | `pm_wakeup_init` |
| `phy_get_rand` † | Random number: the hardware generator mixed with that noise. | nothing |

## Transmit power (`phy_chip_v6.o`)

Power values are in 1/4 dBm. There are six power levels, init bytes 34 to 39, and each data rate uses one of them.

| Function | What it does | Called by |
|---|---|---|
| `phy_set_most_tpw` | Sets the maximum power. This is what `AT+RFPOWER` reaches. **Low values are rounded down a lot**, see above. | `chan14_mic_cfg`, `esp_wifi_set_max_tx_power` |
| `phy_get_most_tpw` | Returns the maximum really used, or init byte 34 if none was set. | `esp_wifi_get_max_tx_power` |
| `set_most_pwr_reg` | Finds the highest level that is not above the maximum. Below the lowest level it takes a fixed step instead and stops the power tracking, see above. | `tx_atten_set_interp` |
| `get_phy_target_power` | Works out the six levels for the current channel, including the supply voltage. | `set_most_pwr_reg`, `tx_pwctrl_background` |
| `tx_atten_set_interp` | Works out the attenuation for the channel and writes it for all 24 data rates. **Its limits at the band edges are off**, see above. | `chip_v6_set_chan_misc`, `chip_v6_set_chan_wakeup_exit`, `phy_set_most_tpw` and 3 more |
| `target_power_add_backoff` | Lowers the six levels by up to 6 dB. | `get_phy_target_power`, `tx_pwctrl_init_cal` |
| `set_rf_gain_stage10` | Writes one analog gain step for all 24 data rates. | `set_most_pwr_reg` |
| `tx_cap_init` | Tunes the transmitter for three parts of the band. | `chip_v6_initialize_bb` |
| `tx_pwctrl_init` | Power calibration on channels 6, 1 and 11. Channel 14 gets a copy of channel 11. | `chip_v6_initialize_bb`, `phy_tx_pwctrl_cali` |
| `tx_pwctrl_init_cal` | The same for one channel. | `tx_pwctrl_init` |
| `check_tx_pwr_cal` | Compares the new power calibration with the stored one. The difference is only kept for display. | `tx_pwctrl_init` |
| `phy_vdd33_set_tpw` † | Adjusts the power for a supply voltage that the caller gives. | SDK `phy_init.c` |
| `get_vdd33_offset` † | Turns a supply voltage into that adjustment. Voltages above 3.3 V count as 3.3 V. | `phy_vdd33_set_tpw` |
| `ram_tx_mac_enable` | Empty. | table slot 30: `rom_pbus_workmode` |
| `ram_tx_mac_disable` | Empty. It does **not** stop the transmitter. | table slot 29: `ram_pbus_debugmode`, `rom_pbus_debugmode` |

## Tests and printing (`phy_chip_v6.o`)

Almost all of these are left out of our firmware. The two that are in it are called with the test off.

| Function | What it does | Called by |
|---|---|---|
| `tx_cont_en` | Turns the continuous-transmit test on. It also switches the limits at the band edges on. | `chip_v6_initialize_bb`, `phy_wakeup_rf`, `tx_cont_cfg` |
| `tx_cont_dis` | Turns that test off and restores four registers. | `chip_v6_initialize_bb`, `phy_wakeup_rf`, `register_chipv6_phy` and 1 more |
| `tx_cont_cfg` † | Calls one of the two. | nothing |
| `target_power_backoff` † | Changes the attenuation of all six levels by one value. | nothing |
| `phy_tx_pwctrl_cali` † | Repeats the power calibration. | nothing |
| `force_rx_gain` † | Fixes the receiver gain. | nothing |
| `rx_blocking_test` † | Switches two receiver settings between two presets. | nothing |
| `set_cca` † | Sets the carrier sense threshold. With 0 as first argument it ignores the second and uses a fixed value. | nothing |
| `sdt_on_noise_start` † | Starts a noise measurement at a chosen moment. **Can wait for ever**, see above. | nothing |
| `phy_get_txpwr_param` † | Reads out the state of the power calibration. | nothing |
| `phy_get_rxnf_param` † | Reads out the noise limit. | nothing |
| `phy_get_freq_param` † | Reads out the applied and the measured frequency offset. | nothing |
| `phy_debug_print` † | Prints noise, gain and offsets in one line. | nothing |
| `phy_init_print` † | Prints all calibration results. The only user of the temperature sensor. | nothing |
| `uart_wait_idle` † | Empties the transmit buffer of the UART given, then waits 100 µs. | nothing |
| `app_test_code` † | Empty. | nothing |

## 160 MHz clock source (`rtc_clock.o`)

| Function | What it does | Called by |
|---|---|---|
| `set_crystal_uart` | Sets the clock source up for a crystal that is not 40 MHz, at every PHY start. Ours has 26 MHz. Starts **UART1** again if the chip was set to boot from SDIO. | `register_chipv6_phy`, `rtc_set_cpu_80m` |
| `change_bbpll160_sleep` | Does the work. The chip really sleeps for 3 RTC ticks so that the new setting takes effect, and the wait for waking has no time limit. | `change_bbpll160`, `rtc_init_clk`, `set_crystal_uart` |
| `change_bbpll160` | Decides after light sleep whether that is needed, from the crystal, the chip version and init byte 100. | `pm_wakeup_init`, `rtc_wakeup_init` |
| `rtc_set_cpu_80m` † | Only calls `set_crystal_uart`. It does not change the CPU clock. | nothing |

## Sleep and the RTC clock (`phy_sleep.o`)

RTC time is counted in ticks of about 6 µs. The exact length is measured.

| Function | What it does | Called by |
|---|---|---|
| `pm_set_sleep_mode` | Stops receiver and transmitter, waits for the MAC, and prepares a sleep mode. Mode 4 only stops the radio; `libphy` uses it before every calibration and channel change. | `chip_v6_set_chan`, `periodic_cal_top`, `phy_close_rf` and 4 more; SDK `esp_sleep.c` |
| `pm_wakeup_init` | Starts them again. Mode 4 is the short way, mode 8 also runs `phy_wakeup_rf`. Nothing uses modes 1 and 2, the only ones that would catch up on a postponed calibration. | `chip_v6_set_chan`, `lmac_check_ac`, `periodic_cal_top` and 3 more |
| `pm_goto_sleep` | Enters light sleep and waits for waking, without a time limit. **Can refuse**, see above. | `rtc_light_sleep_start` |
| `pm_set_sleep_cycles` | Sets the wake-up time, in ticks from now. Remembers whether it is longer than 5,000 ticks. | `change_bbpll160_sleep`, `pm_set_sleep_time`, `rtc_set_sleep_time` and 2 more; SDK `esp_sleep.c` |
| `pm_wait4wakeup` | Waits for the chip to wake or to refuse the sleep. No time limit. Only for modes 1 and 2. | `change_bbpll160_sleep`, `sleep_reset_analog_rtcreg_8266` |
| `pm_check_mac_idle` | Waits until the MAC is idle, about 10 ms at most. **Gives up without a word**, see above. | `pm_set_sleep_mode` |
| `pm_sleep_set_mac` | Stops the transmit queues and the receiver of the MAC. | `pm_set_sleep_mode` |
| `pm_set_wakeup_mac` | Starts them again. | `pm_wakeup_init`, `rtc_wakeup_init` |
| `pm_sleep_opt` | Writes which parts stay powered during sleep. Waits 1 µs. | `pm_sleep_opt_bb_off`, `pm_sleep_opt_bb_on` |
| `pm_sleep_opt_bb_on` | That, with the baseband left on. For modes 2 and 8. | `pm_set_sleep_mode` |
| `pm_sleep_opt_bb_off` | That, with the baseband off. For mode 1. | `pm_set_sleep_mode` |
| `pm_wakeup_opt` | Selects what may wake the chip and what may refuse a sleep. | `change_bbpll160_sleep`, `sleep_reset_analog_rtcreg_8266` |
| `pm_open_rf` | Switches the power of the RF part on. | `pm_wakeup_init` |
| `pm_set_pll_xtal_wait_time` | Sets how long the chip waits for the crystal and the clock source after waking. | `pm_set_sleep_mode`, `sleep_reset_analog_rtcreg_8266` |
| `pm_set_sleep_btco` | Switches the coexistence pins when the radio stops. Only with init byte 51 set, and then it **takes the UART0 receive pin again**, see above. | `pm_set_sleep_mode` |
| `pm_set_wakeup_btco` | The same when the radio starts, see above. | `pm_wakeup_init`, `rtc_wakeup_init` |
| `pm_unmask_bt` | Tells the MAC which transmissions may run next to Bluetooth, from init byte 52. | `pm_set_wakeup_mac` |
| `pm_sdio_nidle` | Returns 1 if the SDIO interface is busy. Always 0 unless the chip was set to boot from SDIO. | `pm_goto_sleep` |
| `pm_rtc_clock_cali` | Measures the length of an RTC tick and averages it. **Can keep a wrong value**, see above. | `pm_rtc_clock_cali_proc` |
| `pm_rtc_clock_cali_trig` † | Only starts such a measurement. | nothing |
| `pm_usec2rtc` † | Microseconds to ticks. Less exact above about 1 s. With an unknown tick length it assumes 5 µs. | `pm_set_sleep_time` |
| `pm_usec2rtc_64` | The same for 64-bit times. | `pm_get_sleep_cycles_64` |
| `pm_rtc2usec` † | Ticks to microseconds. Overflows after about 1 s, see above. | nothing |
| `get_chip_version` | Reads the chip version from the factory fuses, once. | `change_bbpll160`, `pm_set_pll_xtal_wait_time`, `pm_sleep_opt_bb_off` and 2 more |
| `clockgate_watchdog` | Argument 0 sets a clock bit, anything else clears it. Going by the name, 0 stops the watchdog's clock. | `esp_restart`, `lmac_check_ac`, `wifi_pm_close_rf` and 1 more; SDK `esp_fast_boot.c` |
| `sleep_reset_analog_rtcreg_8266` | Puts all sleep settings back to their start values. The chip sleeps for 1,000 ticks, about 6 ms *(derived)*, on the way. | `esp_restart`, `rtc_init`, `rtc_init_clk` |
| `sleep_opt_bb_on_8266` | Older form of `pm_sleep_opt_bb_on`. Used by the function above. | `sleep_reset_analog_rtcreg_8266` |
| `sleep_opt_8266` † | Older form of `pm_sleep_opt`. | nothing |
| `chg_lslp_mem_opt_8266` † | Chooses memory settings for light sleep. `pm_goto_sleep` applies them. | nothing |
| `pm_prepare_to_sleep` † | Empty. | nothing |

## Empty entries (`phy_chip_v6_unused.o`)

| Function | What it does | Called by |
|---|---|---|
| `chip_v6_unset_chanfreq` | Does nothing and returns 0. | operation table: `phy_delete_channel` |
| `chip_v6_set_sense` | Empty. | operation table: `phy_set_sense` |
| `chip_v6_get_sense` † | Empty. | nothing |

## Tuning (`phy_chip_v6_ana.o`)

A tune waits for the synthesizer to lock, in steps of 20 µs and for 2 ms at most.

| Function | What it does | Called by |
|---|---|---|
| `chip_v6_rf_init` | First power-up of the RF part: switches it on, sets the basic analog values and tunes to channel 1. It has a second way for waking that keeps the old channel, but that is never taken: its flag is set only while `phy_wakeup_rf` runs. | operation table: `phy_init`, `rf_init` |
| `rf_i2c_init` | Writes the basic analog values. | `chip_v6_rf_init`, `phy_wakeup_rf` |
| `ram_chip_v6_rx_init` | Writes the basic receiver values. | table slot 34: `chip_v6_rf_init` |
| `chip_v6_set_chan` | Full channel change: stops the radio, tunes, applies the channel settings, calibrates the clock source, starts the radio. **Does nothing in modem sleep**, see above. | `chip_v6_initialize_bb`, `chip_v6_rf_init`, `chip_v6_set_chan_offset` and 3 more; operation table: `RFChannelSel` |
| `chip_60_set_channel` | Tunes, and starts the search at the last capacitor value that worked. Also sets the interference filter. **Can get stuck on a poor start value**, see above. | `chip_v6_set_chan`, `chip_v6_set_chan_wakeup`, `tx_cap_init` and 1 more |
| `ram_set_channel_freq` | Sets the synthesizer to a channel, starts its calibration and waits for the lock if asked. **Any number outside 1 to 13 means 2,484 MHz.** | `chip_60_set_channel` |
| `ram_rfpll_set_freq` | Works out the setting of the synthesizer from frequency, offset and crystal (40, 26 or 24 MHz). | `ram_set_channel_freq`, `set_rf_freq_offset` |
| `ram_restart_cal` | Starts the synthesizer's own calibration. | table slot 54: `phy_wakeup_rf`, `ram_set_channel_freq`, `rom_set_channel_freq` and 1 more |
| `wait_rfpll_cal_end` | Waits for the lock. **Carries on without one**, see above. | `chip_v6_set_chan_wakeup_exit`, `ram_set_channel_freq`, `set_rf_freq_offset` |
| `ram_rfpll_reset` † | Resets the synthesizer. Replaced by `rom_rfpll_reset`. | nothing |
| `set_rf_freq_offset` † | Tunes to a frequency with an offset. | nothing |
| `chip_v6_set_chan_offset` † | Changes the frequency offset and tunes again. Because nothing calls it, the chip never follows the access point's frequency. | nothing |
| `chip_v6_set_chan_wakeup` | First half of a tune while waking, without the wait for the lock. Never runs, see `chip_v6_rf_init`. | `chip_v6_rf_init` |
| `chip_v6_set_chan_wakeup_exit` | Second half: TX settings, then the wait. Never runs either. | `chip_v6_initialize_bb` |
| `set_txcap_reg` | Loads the TX capacitor values for the channel, one set for channels 1 to 3, 4 to 7, 8 to 11 and 12 to 14. | `chip_v6_set_chan_misc`, `chip_v6_set_chan_wakeup_exit`, `phy_wakeup_rf` and 2 more |
| `ram_ana_inf_gating_en` | Sets up the clocks that the analog part takes from the 160 MHz source. | table slot 31: `change_bbpll160_sleep`, `rom_chip_50_set_channel` |

## Gain, power and the analog test bus (`phy_chip_v6_ana.o`)

| Function | What it does | Called by |
|---|---|---|
| `ram_pbus_debugmode` | Takes control of the analog test bus from the hardware. Waits for the receiver without a time limit. | table slot 40: `chip_v6_rf_init`, `phy_bb_rx_cfg`, `ram_rfcal_txiq` and 7 more |
| `ram_pbus_set_rxgain` | Sets the receiver gain through the test bus. | `set_rx_gain_testchip_50` |
| `ram_pbus_xpd_tx_on` | Switches the transmitter on with a given gain through the test bus. | `ram_rfcal_txiq`, `tx_cap_init`, `tx_pwctrl_init` |
| `chip_v6_rxmax_ext_ana` | Analog half of `chip_v6_rxmax_ext`. Also tunes the receiver's first amplifier to the channel. | `chip_v6_rxmax_ext`, `ram_chip_v6_rx_init` |
| `txpwr_offset` | Lowers the six power levels if the supply is below 3.3 V. Runs once, at the first calibration. With init byte 107 from 18 to 36 it uses that voltage instead of measuring. | `chip_v6_initialize_bb` |
| `low_power_set` | Low-power mode of init byte 93: more attenuation and a fixed gain step for all data rates. **Cannot switch it off again**, see above. | `chip_v6_initialize_bb` |

## ADC, supply voltage and temperature (`phy_chip_v6_ana.o`)

One converter does all of this, and also measures the transmit power.

| Function | What it does | Called by |
|---|---|---|
| `readvdd33` | Measures the supply voltage, in 1/1024 V. At least 25 µs. | `phy_get_vdd33`, `txpwr_offset` |
| `phy_get_vdd33` † | The same for programs: stops the radio first. Returns 0xFFFF unless init byte 107 is 255, see above. | `system_get_vdd33`; SDK `phy_init.c`, `adc.c` |
| `test_tout` † | Reads the ADC pin, with the radio stopped. 10 bits. Returns 0xFFFF if init byte 107 is 255. | `system_adc_read`; SDK `adc.c` |
| `phy_adc_read_fast` † | Reads the ADC pin many times in a row. The radio stays on. | `system_adc_read_fast`; SDK `adc.c` |
| `tsen_meas` † | Reads the temperature sensor: a raw number, 200 µs. | `phy_init_print` |
| `phy_get_check_flag` † | Checks that the stored calibration results are plausible. Returns one bit for each group. | nothing |
| `check_data_flag` † | Helper for that. | nothing |

## Transmitter calibration (`phy_chip_v6_cal.o`)

A failed step is noted, but nobody reads the note, see above. Waits are 25 µs for each power reading.

| Function | What it does | Called by |
|---|---|---|
| `rc_cal` | Measures the analog filters once and sets them. 100 µs. Failures go unnoticed, see above. | `chip_v6_initialize_bb` |
| `init_cal_dcoffset` | Finds the transmitter's offset for four gains, 12 steps each. At least 96 µs. Also part of every periodic calibration. | `chip_v6_initialize_bb`, `periodic_cal` |
| `ram_cal_tos_v60` | Does one of those searches. Waits for a ready bit without a time limit. | table slot 58: `init_cal_dcoffset`, `set_rx_gain_cal_iq` |
| `set_txdc_pbus` | Gets the stored offset for a gain, and puts it on the test bus if asked. | `cal_rf_ana_gain`, `init_cal_dcoffset`, `ram_rfcal_txiq` and 3 more |
| `set_rfanagain_dc_reg` | Writes the analog gain for all data rates and the offsets. | `cal_rf_ana_gain`, `init_cal_dcoffset`, `tx_pwctrl_cal` and 1 more |
| `txbbgain2dcoindex` | Which of the four offsets belongs to a gain. | `set_txdc_pbus` |
| `dcoindex2txbbgain` † | The other way round. | nothing |
| `ram_rfcal_txcap` | Tries 32 capacitor settings and keeps the one with the most power. About 1.6 ms *(derived)*. | `tx_cap_init` |
| `ram_rfcal_txiq` | Transmitter IQ calibration. Loads the result into the chip. | `chip_v6_initialize_bb` |
| `txiq_cover` | The search behind it: up to 7 rounds of about 400 µs *(derived)*. Failures go unnoticed, see above. | `ram_rfcal_txiq`, `rom_rfcal_txiq` |
| `txiq_get_mis_pwr` | One measurement for that search. | `txiq_cover` |
| `ram_rfcal_pwrctrl` | Finds the attenuation that gives each wanted power, in up to 10 tries each. | `cal_rf_ana_gain`, `tx_cap_init`, `tx_pwctrl_init_cal` and 2 more |
| `cal_rf_ana_gain` | Chooses the analog gain so that the attenuation stays in its useful range. | `tx_pwctrl_init_cal` |
| `correct_rf_ana_gain` | Moves a few dB between attenuation and analog gain. | `cal_rf_ana_gain`, `tx_pwctrl_cal` |
| `get_rf_gain_qdb` | Size of each analog gain step: 14, 10, 8, 7, 6 or 5, in 1/4 dB. | `check_tx_pwr_cal`, `correct_rf_ana_gain` |
| `tx_pwr_backoff` | Tests whether the amplifier is at its limit, and returns by how much the levels must come down. | `tx_pwctrl_init_cal` |
| `tx_pwr_backoff_old` † | Older version of that test. | nothing |
| `meas_tone_pwr_db` | Sends a test tone and returns its power, in 1/8 dB. | `tx_pwr_backoff`, `tx_pwr_backoff_old` |

## Transmit power while running (`phy_chip_v6_cal.o`)

`ppTask` in `libpp` calls this after retries. It only reads a measurement that is already finished.

| Function | What it does | Called by |
|---|---|---|
| `tx_pwctrl_background` | Compares the last measured power with the wanted one and corrects it. After 2 dB in all it calls `periodic_cal_top`. Off with bit 0 of init byte 99, in low-power mode, with a very low maximum, and while the ADC is read. | `ppTask` |
| `tx_pwctrl_cal` | One correction. The first four are quick, later ones are 1/2 dB at most. | `tx_pwctrl_background` |
| `get_pwctrl_correct` | Adds up small errors until a step is worth it. | `tx_pwctrl_cal` |
| `tx_pwctrl_bg_init` | Prepares the next measurement. | `chip_v6_initialize_bb`, `tx_pwctrl_background` |
| `get_sar_dout` | Turns the converter's results into power, in 1/16 dB. | `tx_pwctrl_cal` |
| `read_sar_dout` | Reads and corrects its 8 results. | `get_sar_dout`, `ram_get_fm_sar_dout`, `readvdd33` and 1 more |
| `ram_get_fm_sar_dout` | Starts one reading, waits 25 µs and until it is done, without a time limit. | table slot 9: `rom_get_power_db`, `rom_txtone_linear_pwr` |
| `ram_set_txbb_atten` | Writes the attenuation of all 24 data rates. | `target_power_backoff`, `tx_atten_set_interp` |
| `get_target_power_offset` | Which of the six power levels a data rate uses. Applies the maximum power. | `ram_set_txbb_atten`, `tx_pwctrl_cal` |
| `get_fcc_1m2m_pwr_offset` | Extra step for two 802.11b rates at the band edges, from init byte 77. The name says 1 and 2 Mbit/s, but it applies to rate numbers 2, 3, 6 and 7, which the SDK lists as 5.5 and 11 Mbit/s. Only active together with those limits, see above. | `get_target_power_offset` |
| `ram_get_bb_atten` † | Turns a gain step into attenuation. | nothing |

## Receiver calibration and odds and ends (`phy_chip_v6_cal.o`)

| Function | What it does | Called by |
|---|---|---|
| `ram_rfcal_rxiq` | Receiver IQ calibration for one gain. | `set_rx_gain_cal_iq` |
| `ram_rxiq_cover_mg_mp` | The search behind it, two rounds. Failures go unnoticed, see above. | table slot 67: `ram_rfcal_rxiq`, `rom_rfcal_rxiq` |
| `ram_rxiq_get_mis` | One measurement for that search. | table slot 18: `ram_rxiq_cover_mg_mp`, `rom_rxiq_cover_mg_mp` |
| `phy_get_bb_freqoffset` | Frequency offset that the receiver measured. 0x7FFF if it has none. It is only reported, never used for tuning. | `wDev_ProcessFiq` |
| `phy_get_bb_evm` | Returns a signal quality value. **Also writes a setting**, which depends on the chip version. | `esp_wifi_init_internal`, `fix_cache_bug` |
| `fix_cache_bug` | Calls `phy_get_bb_evm` with interrupts masked and the flash cache off, at every PHY start. Which bug it works around is not known. | `register_chipv6_phy` |
| `dpd_scale_set` † | Predistortion setting. Predistortion is bypassed. | nothing |
| `dpd_mem_write` † | Writes the predistortion table. | nothing |
| `unsign_to_sign` † | Turns an unsigned field into a signed number. | nothing |

## Internal analog bus (`phy_chip_v5_ana_romfunc.o`)

Reads and writes the analog parts of the chip. Despite the names, none of this is in mask ROM.

| Function | What it does | Called by |
|---|---|---|
| `rom_i2c_writeReg` | Writes one register. Interrupts are masked until the bus is free, **without a time limit**. Replaces the version in mask ROM. | `esp_restart`; table slot 38: `change_bbpll160_sleep`, `chip_60_set_channel`, `chip_v6_initialize_bb` and 26 more |
| `rom_i2c_readReg` | Reads one register in the same way, also **without a time limit**. | table slot 36: `chip_60_set_channel`, `pm_sleep_opt`, `rom_i2c_readReg_Mask` and 2 more |
| `rom_i2c_writeReg_Mask` | Changes some bits of a register: a read, then a write. **An interrupt can come in between**, see above. | table slot 39: `chan14_mic_cfg`, `change_bbpll160_sleep`, `chip_60_set_channel` and 33 more |
| `rom_i2c_readReg_Mask` | Reads some bits of a register. | table slot 37: `chip_v6_rxmax_ext_ana`, `ram_rfcal_rxiq`, `ram_rfcal_txiq` and 7 more |

## Analog test bus (`phy_chip_v5_ana_romfunc.o`)

A second bus. It lets software switch the receiver and transmitter stages by hand during calibration.

| Function | What it does | Called by |
|---|---|---|
| `rom_pbus_force_test` | Writes one value. Waits until it is taken, without a time limit. | table slot 43: `cal_rf_ana_gain`, `chip_v6_rf_init`, `init_cal_dcoffset` and 20 more |
| `rom_pbus_rd` | Reads one value. | table slot 44: `ram_pbus_debugmode`, `ram_pbus_set_rxgain`, `readvdd33` and 3 more |
| `rom_pbus_enter_debugmode` | Takes control, switches the receiver off and the transmitter on. | table slot 41: `init_cal_dcoffset` |
| `rom_pbus_exit_debugmode` | Undoes that. | table slot 42: `init_cal_dcoffset`, `ram_rfcal_txiq`, `rom_rfcal_txcap` and 1 more |
| `rom_pbus_workmode` | Gives control back to the hardware. | table slot 47: `chip_v6_rf_init`, `phy_bb_rx_cfg`, `rom_pbus_exit_debugmode` and 4 more |
| `rom_pbus_debugmode` † | Older version of `ram_pbus_debugmode`. | nothing |
| `rom_pbus_xpd_rx_on` | Switches the receiver on. | table slot 49: `rom_pbus_exit_debugmode`, `rom_rfcal_pwrctrl`, `set_rx_gain_testchip_50` and 2 more |
| `rom_pbus_xpd_rx_off` | Switches it off. | table slot 48: `ram_rfcal_txiq`, `rom_pbus_enter_debugmode`, `rom_rfcal_pwrctrl` and 4 more |
| `rom_pbus_xpd_tx_on` | Switches the transmitter on. | table slot 51: `rom_rfcal_pwrctrl`, `rom_rfcal_txcap`, `rom_rfcal_txiq` |
| `rom_pbus_xpd_tx_on__low_gain` | The same with low gain. | table slot 52: `rom_pbus_enter_debugmode`, `set_rx_gain_cal_iq` |
| `rom_pbus_xpd_tx_off` | Switches it off. | table slot 50: `chip_v6_rf_init`, `rom_pbus_exit_debugmode`, `rom_rfcal_pwrctrl` and 3 more |
| `rom_pbus_set_rxgain` | Older version of `ram_pbus_set_rxgain`. | table slot 45: not used |
| `rom_pbus_set_txgain` | Sets the transmitter gain. | table slot 46: not used |

## Synthesizer and older versions (`phy_chip_v5_ana_romfunc.o`)

| Function | What it does | Called by |
|---|---|---|
| `rom_rfpll_reset` | Resets the synthesizer with 5 fixed values. | table slot 55: `phy_wakeup_rf`, `ram_set_channel_freq`, `rom_set_channel_freq` and 1 more |
| `rom_write_rfpll_sdm` | Loads the setting for a frequency. | table slot 56: `phy_wakeup_rf`, `ram_set_channel_freq`, `rom_set_channel_freq` and 1 more |
| `rom_chip_v5_tx_init` | Writes 11 fixed transmitter values. | table slot 35: `rf_i2c_init` |
| `rom_rfpll_set_freq` | Older version of `ram_rfpll_set_freq`. Knows only 26 and 40 MHz crystals. | table slot 57: `rom_set_channel_freq` |
| `rom_restart_cal` † | Older version of `ram_restart_cal`. | nothing |
| `rom_set_channel_freq` | Older version of `ram_set_channel_freq`. | table slot 32: `rom_chip_50_set_channel` |
| `rom_chip_50_set_channel` | Older version of `chip_60_set_channel`. | table slot 33: not used |
| `rom_chip_v5_rx_init` † | Older version of `ram_chip_v6_rx_init`. | nothing |
| `rom_ana_inf_gating_en` † | Older version of `ram_ana_inf_gating_en`. | nothing |
| `rom_phy_reset_req` | Clears four power bits of the RF part. | table slot 53: not used |

## Calibration helpers (`phy_chip_v5_cal_romfunc.o`)

| Function | What it does | Called by |
|---|---|---|
| `rom_pbus_dco___SA2` | Finds the receiver's offset for one gain, in up to 12 steps for each of two stages. | table slot 59: `set_rx_gain_testchip_50` |
| `rom_rfcal_txiq_set_reg` | Loads a transmitter IQ correction, limited to ±15 and ±31. | table slot 66: `txiq_cover` |
| `rom_rfcal_rxiq_set_reg` | The same for the receiver. | table slot 62: `ram_rxiq_cover_mg_mp`, `rom_rxiq_cover_mg_mp` |
| `rom_set_txiq_cal` | Sets two analog bits from the signs of the transmitter correction. | table slot 69: `ram_rfcal_rxiq`, `rom_rfcal_rxiq` |
| `rom_rfcal_txiq_cover` | Empty. | table slot 65: not used |
| `rom_rfcal_txiq` | Older version of `ram_rfcal_txiq`. | table slot 64: not used |
| `rom_rfcal_rxiq` | Older version of `ram_rfcal_rxiq`. | table slot 61: not used |
| `rom_rfcal_txcap` | Older version of `ram_rfcal_txcap`. | table slot 63: not used |
| `rom_rfcal_pwrctrl` | Older version of `ram_rfcal_pwrctrl`. | table slot 60: not used |
| `rom_set_txbb_atten` | Older version of `ram_set_txbb_atten`. | table slot 68: not used |
| `rom_cal_tos_v50` † | Older version of `ram_cal_tos_v60`. | nothing |
| `rom_rxiq_cover_mg_mp` † | Older version of `ram_rxiq_cover_mg_mp`. | nothing |

## Carrier sense, test tones and arithmetic (`phy_chip_v5_romfunc.o`)

This object also holds the function table. `phy_get_romfuncs` returns it.

| Function | What it does | Called by |
|---|---|---|
| `rom_chip_v5_enable_cca` | Turns carrier sense on. Reached through `phy_enable_agc`. | table slot 2: not used; operation table: `phy_enable_agc` |
| `rom_chip_v5_disable_cca` | Turns it off. Reached through `phy_disable_agc`. | table slot 1: not used; operation table: `phy_disable_agc` |
| `rom_chip_v5_sense_backoff` | Makes the receiver less sensitive by a given amount. | table slot 3: `phy_bb_rx_cfg` |
| `rom_start_tx_tone` | Sends up to three test tones. | table slot 26: `meas_tone_pwr_db`, `ram_rfcal_pwrctrl`, `ram_rfcal_rxiq` and 5 more |
| `rom_stop_tx_tone` | Stops them. | table slot 27: `meas_tone_pwr_db`, `ram_rfcal_pwrctrl`, `ram_rfcal_rxiq` and 7 more |
| `rom_txtone_linear_pwr` | Adds up several power readings of a tone. | table slot 28: `ram_rfcal_txcap`, `rom_rfcal_txcap`, `txiq_get_mis_pwr` |
| `rom_get_power_db` | Takes one power reading, in 1/16 dB. | table slot 11: `meas_tone_pwr_db`, `ram_rfcal_pwrctrl`, `rom_rfcal_pwrctrl` |
| `rom_linear_to_db` | Logarithm: 48 for each doubling. | table slot 14: `get_sar_dout`, `get_vdd33_offset`, `rom_get_power_db` and 1 more |
| `rom_abs_temp` | Plain absolute value. It has **nothing to do with temperature**. | table slot 0: `check_tx_pwr_cal`, `noise_init`, `phy_dig_spur_set` and 5 more |
| `rom_mhz2ieee` | Frequency to channel number. | table slot 17: `chip_v6_set_chanfreq` |
| `rom_get_bb_atten` | Turns a gain step into attenuation. | table slot 7: `rom_rfcal_pwrctrl` |
| `rom_dc_iq_est` | Average of the received signal, used to find its offset. | table slot 4: `rom_pbus_dco___SA2` |
| `rom_iq_est_enable` | Starts the hardware that measures received signals and waits until it is done, without a time limit. | table slot 13: `ram_rxiq_cover_mg_mp`, `rom_dc_iq_est`, `rom_rxiq_cover_mg_mp` and 1 more |
| `rom_iq_est_disable` | Stops it. | table slot 12: `ram_rxiq_cover_mg_mp`, `rom_dc_iq_est`, `rom_rxiq_cover_mg_mp` and 1 more |
| `rom_get_corr_power` | Reads three power values from that hardware. | table slot 8: not used |
| `rom_sar_init` | Switches the converter on. | table slot 19: `phy_adc_read_fast`, `phy_get_vdd33`, `reduce_current_init` and 3 more |
| `rom_en_pwdet` | Connects the converter to the power detector. | table slot 6: `ram_rfcal_txiq`, `rom_rfcal_pwrctrl`, `rom_rfcal_txcap` and 3 more |
| `rom_set_txclk_en` | Forces the transmitter clock on, for calibration. | table slot 15: `ram_rfcal_txiq`, `rom_rfcal_txiq`, `rom_start_tx_tone` and 1 more |
| `rom_set_rxclk_en` | Forces the receiver clock on. | table slot 16: `ram_rfcal_rxiq`, `rom_rfcal_rxiq`, `set_rx_gain_cal_iq` |
| `rom_set_ana_inf_tx_scale` | Signal level of the transmitter's converter. | table slot 20: `ram_rfcal_rxiq`, `rom_rfcal_pwrctrl`, `rom_rfcal_rxiq` and 1 more |
| `rom_set_loopback_gain` | Gain of the path from transmitter to receiver that calibration uses. | table slot 21: `set_rx_gain_cal_iq` |
| `phy_get_romfuncs` † | Returns the function table. | nothing |
| `rom_get_fm_sar_dout` † | Older version of `ram_get_fm_sar_dout`. | nothing |
| `rom_rxiq_get_mis` † | Older version of `ram_rxiq_get_mis`. | nothing |
| `rom_get_noisefloor` † | Older version of `ram_get_noisefloor`. | nothing |
| `rom_set_noise_floor` † | Older version of `ram_set_noise_floor`. | nothing |
| `rom_start_noisefloor` † | Older version of `ram_start_noisefloor`. | nothing |
| `rom_tx_mac_enable` † | Would switch the MAC's transmitter on. The function table has an empty function in its place. | nothing |
| `rom_tx_mac_disable` † | Would switch it off. Replaced in the same way. | nothing |
