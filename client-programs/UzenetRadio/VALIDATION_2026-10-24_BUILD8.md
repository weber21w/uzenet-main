# Radio build 8: startup link-proof timeout

Reproduced build 7's exact `ESP8266 UZENET BOOTSTRAP NOT RESPONDING` message by
delaying the second raw link pong by 2.2 seconds in the web emulator. The first
link check, ROM identity, capabilities and local AT baud transition succeeded.
The final Internet round trip inherited the one-second AT verification timeout;
the client then stayed in its recovery menu after the late reply arrived.

Build 8 retries the final link proof for at least five seconds, without repeating
the UART transition. Exhaustion returns a server-link failure rather than an ESP
UART failure. The original user's precise network conditions are not known;
this fixes a reproduced path to the reported startup error.

Host tests cover two dropped pongs followed by success, bounded timeout with no
pong, and exactly one UART reopen in each case. The complete AVR host suite passed.
The browser regression injects the same 2.2-second delay before playback.

Application flash: 58,596 bytes. Static SRAM: 3,673 bytes, leaving 423 bytes.
ROM SHA256: `b828cfe5eb5a4489d75c41f713e04a7b54d6d9ff723e0365f414ca1712d68d4e`.
Artifacts and logs: `C:/uzenet-master/build/radio-startup/`.

The delayed-reply browser run reached 4-bit/60Hz with zero underruns, drops or local restarts. Spectrum controls and simulated-disconnect reconnect passed. Build 8 was published to Radio entry 7; the public download matches the SHA256 above.

