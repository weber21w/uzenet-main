#pragma once
/* 262 decoder calls between raster refills need 38 seven-sample bytes. */
#define SPEECH_BUFFER_BYTES 38
#define SPEECH_REFILL_CYCLES (928+23*(SPEECH_BUFFER_BYTES-36))
