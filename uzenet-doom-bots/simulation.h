#ifndef DOOM_BOT_SIMULATION_H
#define DOOM_BOT_SIMULATION_H
#include <stddef.h>
#include <stdint.h>
#define DOOM_SIM_API __attribute__((visibility("default")))
DOOM_SIM_API int doom_sim_init(const char *bundle,uint16_t seed,uint8_t humans,uint8_t limit);
DOOM_SIM_API size_t doom_sim_state(uint8_t *data,size_t capacity);
DOOM_SIM_API int doom_sim_restore(const uint8_t *data,size_t length,uint8_t humans);
DOOM_SIM_API void doom_sim_step(const uint8_t pads[12],uint8_t humans);
DOOM_SIM_API void doom_sim_bot(uint8_t seat,uint8_t input[3]);
DOOM_SIM_API uint32_t doom_sim_frame(void);
DOOM_SIM_API void doom_sim_config(uint8_t limit,uint8_t config[19]);
DOOM_SIM_API const uint8_t *doom_sim_bundle_hash(void);
#endif
