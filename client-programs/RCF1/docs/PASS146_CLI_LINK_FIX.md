# Pass 146 - AVR cli() link fix

Pass145 introduced a small critical section around publication of the three-byte
SPI row address records. The source used `cli()` but did not include
`<avr/interrupt.h>`, so avr-gcc treated `cli` as an undeclared external function
and the final link failed.

Pass146 adds the AVR interrupt header. No camera logic, renderer code, SPI timing,
HSync timing, or input handling changed.
