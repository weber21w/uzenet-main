#pragma once
/* 253 decoder calls between raster refills need 37 seven-sample bytes. */
#define SPEECH_BUFFER_BYTES 37
#define SPEECH_REFILL_CYCLES (928+23*(SPEECH_BUFFER_BYTES-36))
