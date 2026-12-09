/* UNOS VICE headless frontend hooks. GPL-2.0-or-later. */
#ifndef UNOS_HEADLESS_H
#define UNOS_HEADLESS_H
struct mouse_func_s;
void unos_headless_tick(void);
void unos_headless_mouse(const struct mouse_func_s *funcs);
void unos_headless_vdc_origin(unsigned int line,unsigned int frame);
#endif
