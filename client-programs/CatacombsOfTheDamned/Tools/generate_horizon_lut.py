#!/usr/bin/env python3
DISPLAY_WIDTH = 128
TILT_MIN = -64
TILT_MAX = 63
print('#ifndef HORIZON_OFFSET_LUT_INC_H')
print('#define HORIZON_OFFSET_LUT_INC_H')
print('')
print('#define HORIZON_TILT_LUT_MIN (-64)')
print('#define HORIZON_TILT_LUT_MAX 63')
print('#define HORIZON_TILT_LUT_RANGE 128')
print('')
print('const int8_t horizonOffsetLUT[HORIZON_TILT_LUT_RANGE * DISPLAY_WIDTH] PROGMEM =')
print('{')
for tilt in range(TILT_MIN, TILT_MAX + 1):
	vals=[]
	for x in range(DISPLAY_WIDTH):
		dx=(DISPLAY_WIDTH//2)-x
		off=(dx*tilt)>>8
		if off < -128: off=-128
		if off > 127: off=127
		vals.append(str(off))
	end=',' if tilt != TILT_MAX else ''
	print('\t' + ','.join(vals) + end)
print('};')
print('')
print('#endif')
