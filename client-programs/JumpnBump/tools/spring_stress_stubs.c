/* Unused virtual-device/network front ends. SNES input uses real cu_ctr.c. */
#define STUB(name) unsigned name(){return 0;}
unsigned cu_esp_uzebox_status(){return 32;}
unsigned cu_esp_uzebox_read_ready(){return 0;}
unsigned cu_esp_uzebox_write_ready(){return 1;}
STUB(cu_esp_reset_pin) STUB(cu_esp_uzebox_modify)
STUB(cu_hap_process) STUB(cu_kbd_process)
STUB(cu_esp_uzebox_write) STUB(cu_esp_uzebox_read)
STUB(cu_kbd_set_vdev_session) STUB(cu_multitap_get_slot_vdev)
STUB(cu_vdev_get) STUB(cu_vdev_build_low_active_packet)
STUB(cu_gun_get_enabled) STUB(cu_gun_get_latched)
STUB(cu_vdev_reset) STUB(cu_multitap_reset)
STUB(cu_kbd_reset_sessions) STUB(cu_hap_reset_sessions)
STUB(cu_kbd_get_enabled) STUB(cu_mouse_get_enabled) STUB(cu_gun_any_enabled)
STUB(cu_multitap_apply_timeouts) STUB(cu_multitap_process_ctrl)
STUB(cu_multitap_get_active_slot) STUB(cu_multitap_get_probe_pending)
STUB(cu_multitap_get_tap_present) STUB(cu_multitap_set_probe_pending)
STUB(cu_gun_latch_event) STUB(cu_multitap_get_probe_byte)
STUB(cu_multitap_touch_activity) STUB(cu_kbd_response_for_port_command)
STUB(cu_hap_route_payload_port) STUB(cu_gun_reset)
STUB(cu_log) STUB(cu_error) STUB(cu_message)
void cu_uart_debug_logic_capture_set(int a,int b){}
unsigned char cu_uart_pa7(unsigned char a,unsigned char b,unsigned char c,unsigned d){return c;}

unsigned cu_kbd_bypassed;
unsigned cu_vdev_build_snes_mouse_packet(void){return 0;}
