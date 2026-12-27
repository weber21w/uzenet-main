# SPI SFX contention fix

The scanline mixer refills music just in time across phases 0/1/2.  The prior
resident-SFX start path paused the scanline SPI producer and immediately read
the first two SFX bytes from SPI RAM.  If a gameplay/menu SFX was triggered
while a music seek/read pair was in flight, that pause aborted the transaction
and discarded its fetched pair.  The following music byte boundary could then
underrun, producing an ADPCM predictor jump that is heard as a static click.

The three EX SFX resources (score, menu-click, menu-blip) are resident at fixed
SPI-RAM addresses.  During `AstroExAudioInit()`, while scanline SPI is already
stopped, the backend now caches the first two packed bytes of each resource in
six SRAM bytes total.  Runtime SFX starts copy that cached pair into the existing
two-byte SFX queue and never touch SPI/CS/SPDR.  The normal phase-4/5/6 producer
continues fetching all later SFX pairs.

The ADPCM accumulator remains 8-bit wrapping intentionally; this matches the
pre-scanline C decoder and the generated 195-state LUT exactly.
