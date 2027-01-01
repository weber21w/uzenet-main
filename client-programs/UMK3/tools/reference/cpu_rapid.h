/* GPL-3.0-or-later. Resumable MKDRONE drone_rfp, one wake per field. */
#ifndef UMK3_CPU_RAPID_H
#define UMK3_CPU_RAPID_H
#include <stdint.h>
enum { UMK3_RAPID_NONE,UMK3_RAPID_START,UMK3_RAPID_PAUSE,UMK3_RAPID_RETRACT };
typedef struct {uint8_t phase,remaining,variant,age;} Umk3CpuRapid;
void umk3_cpu_rapid_begin(Umk3CpuRapid *,uint8_t low);
/* Returns nonzero at the end of retraction. Entry field does not wake. */
uint8_t umk3_cpu_rapid_wake(Umk3CpuRapid *);
/* Call once after startup's ninth field. Contact includes a blocked strike. */
void umk3_cpu_rapid_contact(Umk3CpuRapid *,uint8_t contact);
/* Row in the existing human punch directory; resamples retract from 2 to 3. */
uint8_t umk3_cpu_rapid_frame(const Umk3CpuRapid *);
#endif
