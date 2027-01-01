/* GPL-3.0-or-later. MKDRONE threshold is inclusive native55Hz age72. */
#include "cpu_charge.h"
uint8_t umk3_cpu_kano_charging(uint8_t kano,uint8_t own_lk,uint16_t age){
    return kano&&own_lk&&age>=72;
}
