#ifndef SPI_TIMING_H
#define SPI_TIMING_H
#include <stdint.h>
#define BACKUP 124416UL
#define PLAN (BACKUP+61952UL)
#define RESULTS (PLAN+512UL)
typedef struct {uint8_t phase,gap,spacing;uint16_t length;uint32_t trials,wcol,mismatch,timeouts,reference_faults,first_address;uint8_t expected,actual,spsr,spcr;} ProbeResult;
extern volatile ProbeResult probe_result;
extern uint8_t sample_data[2305];
extern uint8_t probe_spacing;
uint16_t ref_byte(uint8_t);
void settle(void),spi_setup(void),clear_flags(void);
uint8_t reference_check(void);
void reference_diagnose(void);
void emit_ram_diag(uint8_t divider,uint8_t mode,uint8_t a,uint8_t b);
void run_controller(uint8_t,uint32_t);
void run_ram(uint8_t,uint8_t,uint16_t,uint32_t);
void emit_result(void);
#endif
