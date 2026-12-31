"""Install an additive overlay only onto the pinned ESP-AT source tree.
Does not flash hardware, change partitions/configured command families, or touch
the existing Uzenet server/approved firmware. Reapplying unchanged files is OK.
"""
import argparse, hashlib, json, pathlib, shutil, subprocess
ROOT=pathlib.Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser();ap.add_argument('checkout',type=pathlib.Path)
ap.add_argument('--target',choices=('esp8266','esp32c3'),default='esp8266')
args=ap.parse_args();tree=args.checkout.resolve()
c3=args.target=='esp32c3'
lock=json.loads((ROOT/('upstream.c3.lock.json' if c3 else 'upstream.lock.json')).read_text())
def git(*args):return subprocess.check_output(['git','-C',str(tree),*args],text=True).strip()
assert git('rev-parse','HEAD')==lock['commit'],'Unexpected ESP-AT revision'
relative='main/interface/uart/at_uart_task.c'
original=subprocess.check_output(['git','-C',str(tree),'show','HEAD:'+relative]).decode()
basis=original
if c3:
    for old,new in [('esp_at_interface.h','at_interface.h'),('at_uart_read_data','at_port_read_data'),('at_uart_write_data','at_port_write_data'),('at_uart_get_data_len','at_port_get_data_length'),('at_uart_wait_tx_done','at_port_wait_write_complete')]:
        basis=basis.replace(old,new)
changed=basis.replace('#include "at_interface.h"','#include "at_interface.h"\n#include "un_esp.h"')
for old,new in [('read_data = at_port_read_data','read_data = un_at_read'),
                ('write_data = at_port_write_data','write_data = un_at_write'),
                ('get_data_length = at_port_get_data_length','get_data_length = un_at_available'),
                ('wait_write_complete = at_port_wait_write_complete','wait_write_complete = un_at_wait')]:
    assert changed.count(old)==1;changed=changed.replace(old,new)
if not c3:
    read_anchor='        return uart_read_bytes(esp_at_uart_port,buf,len,ticks_to_wait);'
    assert changed.count(read_anchor)==1
    changed=changed.replace(read_anchor,'''#ifdef CONFIG_UN_UART_PATH_TRACE
            int32_t count=uart_read_bytes(esp_at_uart_port,buf,len,ticks_to_wait);
            un_uart_trace_read(buf,len,count);return count;
    #else
    '''+read_anchor+'\n#endif')
changed=changed.replace('esp_at_port_recv_data_notify(', 'un_uart_notify(')
changed=changed.replace('esp_at_port_recv_data_notify (', 'un_uart_notify (')
# Observe error events without replacing upstream recovery or notifications.
anchor='            switch (event.type) {'
assert changed.count(anchor)==1
changed=changed.replace(anchor,'            un_uart_error(event.type);\n'+anchor)
anchor='                    } else if (event.type == UART_BUFFER_FULL) {'
assert changed.count(anchor)==1
changed=changed.replace(anchor,anchor+'\n                        un_uart_error(event.type);')
anchor='            | UART_RXFIFO_OVF_INT_ENA_M,'
assert changed.count(anchor)==1
changed=changed.replace(anchor,'            | UART_RXFIFO_OVF_INT_ENA_M | UART_FRM_ERR_INT_ENA_M | UART_PARITY_ERR_INT_ENA_M,')
anchor='            //Others'
assert changed.count(anchor)==1
changed=changed.replace(anchor,'            case UART_FRAME_ERR:\n            case UART_PARITY_ERR:\n                break;\n\n'+anchor)
anchor='            case UART_FIFO_OVF:'
assert changed.count(anchor)==1;changed=changed.replace(anchor,anchor+'\n                un_uart_overflow();')
anchor='    at_uart_init();'
assert changed.count(anchor)==1;changed=changed.replace(anchor,anchor+'\n    un_platform_init();')
anchor=('void at_uart_transmit_mode_switch_cb(esp_at_status_type status)\n{' if c3 else 'void at_status_callback (esp_at_status_type status)\n{')
assert changed.count(anchor)==1;changed=changed.replace(anchor,anchor+'\n    un_at_status(status);')
anchor=('void at_interface_start(void)\n{' if c3 else 'void at_custom_init(void)\n{')
assert changed.count(anchor)==1;changed=changed.replace(anchor,anchor+'\n    un_start();')
if c3:
    changed=changed.replace('#include "at_interface.h"','#include "esp_at_interface.h"\n#include "un_c3.h"')
end=changed.rfind('#endif')
changed=changed[:end]+'#include "un_esp.inc"\n'+changed[end:]
def normalize(s):return s.replace('\r\n','\n')
target=tree/relative
copies={
 'firmware/un_small_alloc.cpp':'main/un/un_small_alloc.cpp',
 'firmware/un_compact_crypto.c':'main/un/un_compact_crypto.c',
 'firmware/un_compact_crypto_xtensa.S':'main/un/un_compact_crypto_xtensa.S',
 'firmware/un_coproc_asm_xtensa.S':'main/un/un_coproc_asm_xtensa.S',
 'firmware/un_at17_xtensa.S':'main/un/un_at17_xtensa.S',
 'firmware/un_uart0_fast.S':'main/un/un_uart0_fast.S',
 'include/un_uart0_fast.h':'main/un/un_uart0_fast.h',
 'include/un_uart_handoff.h':'main/un/un_uart_handoff.h',
 'firmware/un_uart_handoff.c':'main/un/un_uart_handoff.c',
 'include/un_uart_path.h':'main/un/un_uart_path.h',
 'src/un_uart_path.c':'main/un/un_uart_path.c',
 'firmware/un_uart_path_trace.c':'main/un/un_uart_path_trace.c',
 'firmware/un_radio_generator.c':'main/un/un_radio_generator.c',
 'include/un_rx_filter.h':'main/un/un_rx_filter.h',
 'include/un_rx_path.h':'main/un/un_rx_path.h',
 'src/un_rx_path.c':'main/un/un_rx_path.c',
 'firmware/un_rx_path.inc':'main/interface/uart/un_rx_path.inc',
 'src/un_rx_filter.c':'main/un/un_rx_filter.c',
 'src/un_rx_filter_at.c':'main/un/un_rx_filter_at.c',
 'src/un_feature_policy.c':'main/un/un_feature_policy.c',
 'src/un_at17.c':'main/un/un_at17.c',
 'include/un_network_bench.h':'main/un/un_network_bench.h',
 'firmware/un_network_bench.inc':'main/interface/uart/un_network_bench.inc',
 'firmware/un_beacon_trace.inc':'main/interface/uart/un_beacon_trace.inc',
 'firmware/un_link_liveness.inc':'main/interface/uart/un_link_liveness.inc',
 'firmware/un_saved_link.inc':'main/interface/uart/un_saved_link.inc',
 'firmware/un_tls_session.inc':'main/interface/uart/un_tls_session.inc',
 'firmware/un_crash.inc':'main/interface/uart/un_crash.inc',
 'firmware/un_rx_filter.inc':'main/interface/uart/un_rx_filter.inc',
 'include/un_radio_pace.h':'main/un/un_radio_pace.h',
 'firmware/un_radio_pace.inc':'main/interface/uart/un_radio_pace.inc',
 'firmware/un_esp.h':'main/include/un_esp.h',
 'firmware/un_boot.inc':'main/interface/uart/un_boot.inc',
 'firmware/un_runtime_trace.inc':'main/interface/uart/un_runtime_trace.inc',
 'include/un_runtime_trace.h':'main/un/un_runtime_trace.h',
 'firmware/un_failure_record.inc':'main/interface/uart/un_failure_record.inc',
 'include/un_failure_record.h':'main/un/un_failure_record.h',
 'firmware/un_close_record.inc':'main/interface/uart/un_close_record.inc',
 'include/un_close_record.h':'main/un/un_close_record.h',
 'firmware/un_stream_record.inc':'main/interface/uart/un_stream_record.inc',
 'include/un_stream_record.h':'main/un/un_stream_record.h',
 'firmware/un_boot_browser.inc':'main/interface/uart/un_boot_browser.inc',
 'include/un_boot_stream.h':'main/un/un_boot_stream.h',
 'src/un_boot_stream.c':'main/un/un_boot_stream.c',
 'include/un_boot_pace.h':'main/un/un_boot_pace.h',
 'src/un_boot_pace.c':'main/un/un_boot_pace.c',
 'firmware/un_esp.inc':'main/interface/uart/un_esp.inc',
 'firmware/un_coproc.inc':'main/interface/uart/un_coproc.inc',
 'firmware/un_sys_ctl.inc':'main/interface/uart/un_sys_ctl.inc',
 'firmware/un_lan_room.inc':'main/interface/uart/un_lan_room.inc',
 'firmware/un_mux.inc':'main/interface/uart/un_mux.inc',
 'firmware/un_boot6.inc':'main/interface/uart/un_boot6.inc',
 'firmware/un_net.inc':'main/interface/uart/un_net.inc',
 'firmware/un_diagnostics.inc':'main/interface/uart/un_diagnostics.inc',
 'firmware/un_fault.inc':'main/interface/uart/un_fault.inc',
 'firmware/un_mac_sha256.h':'main/interface/uart/un_mac_sha256.h',
 'firmware/un_mac_bench.inc':'main/interface/uart/un_mac_bench.inc',
 'include/un_diagnostics.h':'main/un/un_diagnostics.h',
 'include/un_network_policy.h':'main/un/un_network_policy.h',
 'include/un_beacon_trace.h':'main/un/un_beacon_trace.h',
 'include/un_link_liveness.h':'main/un/un_link_liveness.h',
 'include/un_saved_link.h':'main/un/un_saved_link.h',
 'include/un_tls_session.h':'main/un/un_tls_session.h',
 'include/un_wifi_fast.h':'main/un/un_wifi_fast.h',
 'include/un_startup_trace.h':'main/un/un_startup_trace.h',
 'firmware/Kconfig':'main/un/Kconfig',
 'include/un_wire.h':'main/un/un_wire.h',
 'include/un_session.h':'main/un/un_session.h',
 'include/un_flow.h':'main/un/un_flow.h',
 'include/un_relay.h':'main/un/un_relay.h',
 'include/un_client.h':'main/un/un_client.h',
 'include/un_game.h':'main/un/un_game.h',
 'include/un_endpoint.h':'main/un/un_endpoint.h',
 'include/un_services.h':'main/un/un_services.h',
 'include/un_scores.h':'main/un/un_scores.h',
 'include/un_oob.h':'main/un/un_oob.h',
 'include/un_snapshot.h':'main/un/un_snapshot.h',
 'include/un_jnb_arena.h':'main/un/un_jnb_arena.h',
 'include/un_recovery.h':'main/un/un_recovery.h',
 'include/un_pace.h':'main/un/un_pace.h',
 'include/uzenet_coproc.h':'main/un/uzenet_coproc.h',
 'include/uzenet_coproc_timing.h':'main/un/uzenet_coproc_timing.h',
 'include/un_room_core.h':'main/un/un_room_core.h',
 'include/un_mux_core.h':'main/un/un_mux_core.h',
 'include/un_voice_core.h':'main/un/un_voice_core.h',
 'include/un_boot6_host.h':'main/un/un_boot6_host.h',
 'src/un_wire.c':'main/un/un_wire.c',
 'src/un_session.c':'main/un/un_session.c',
 'src/un_relay.c':'main/un/un_relay.c',
 'src/un_client.c':'main/un/un_client.c',
 'src/un_game.c':'main/un/un_game.c',
 'src/un_endpoint.c':'main/un/un_endpoint.c',
 'src/un_services.c':'main/un/un_services.c',
 'src/un_scores.c':'main/un/un_scores.c',
 'src/un_oob.c':'main/un/un_oob.c',
 'src/un_pace.c':'main/un/un_pace.c',
 'src/un_direct.c':'main/un/un_direct.c',
 'src/uzenet_coproc.c':'main/un/uzenet_coproc.c',
 'src/uzenet_coproc_cpu.c':'main/un/uzenet_coproc_cpu.c',
 'src/un_room_core.c':'main/un/un_room_core.c',
 'src/un_mux_core.c':'main/un/un_mux_core.c',
 'src/un_voice_core.c':'main/un/un_voice_core.c',
 'src/un_boot6_host.c':'main/un/un_boot6_host.c'}
generated=[]
manifest=tree/'.uzenet-overlay.json'
previous=json.loads(manifest.read_text()) if manifest.exists() else {}
if c3:
    copies={src:dest.replace('main/include/', 'main/interface/include/') for src,dest in copies.items()}
    copies['firmware/un_c3.h']='main/interface/include/un_c3.h'
    for name in ('factory_param','server_cert','server_key','server_ca',
                 'client_cert','client_key','client_ca','wpa2_cert','wpa2_key',
                 'wpa2_ca','mqtt_cert','mqtt_key','mqtt_ca'):
        # One generator is installed under each name expected by ESP-AT.
        destination='components/customized_partitions/generation_tools/'+name+'.py'
        path=tree/destination
        source=ROOT/'tools/c3_partition.py'
        if path.exists() and path.read_bytes()!=source.read_bytes() and hashlib.sha256(path.read_bytes()).hexdigest()!=previous.get(destination):
            raise SystemExit('Local C3 partition generator changes: '+name)
        path.write_bytes(source.read_bytes())
        generated.append(destination)
manifest=tree/'.uzenet-overlay.json'
previous=json.loads(manifest.read_text()) if manifest.exists() else {}
def digest(b):return hashlib.sha256(b).hexdigest()
predecessor=changed.replace('                un_uart_overflow();\n','')
known_prior=bool(previous) and normalize(target.read_text())==normalize(predecessor)
assert normalize(target.read_text()) in (normalize(original),normalize(changed)) or digest(target.read_bytes())==previous.get(relative) or known_prior, 'Local UART changes: refusing overwrite'
for source,destination in copies.items():
    path=tree/destination
    if path.exists():
        assert digest(path.read_bytes()) in (digest((ROOT/source).read_bytes()),previous.get(destination)), 'Modified overlay file: '+destination
kpath=tree/'main/Kconfig'
koriginal=subprocess.check_output(['git','-C',str(tree),'show','HEAD:main/Kconfig']).decode()
kchanged=koriginal+'\nsource "$ESP_AT_PROJECT_PATH/main/un/Kconfig"\n'
assert normalize(kpath.read_text()) in (normalize(koriginal),normalize(kchanged))
cpath=tree/'main/CMakeLists.txt'
coriginal=subprocess.check_output(['git','-C',str(tree),'show','HEAD:main/CMakeLists.txt']).decode()
anchor='INCLUDE_DIRS ${includes}' if c3 else 'INCLUDE_DIRS "include"'
assert coriginal.count(anchor)==1
cchanged=coriginal.replace(anchor,anchor+' "un"')+'\nif(CONFIG_UN_ENABLE)\nset_source_files_properties(un/un_wire.c PROPERTIES COMPILE_DEFINITIONS UN_WIRE_DIAGNOSTICS=1)\nendif()\n'
if not c3:
    # Fewer registers spilled in loops: about 1 KiB smaller, and faster
    cchanged+='set_source_files_properties(un/uzenet_coproc.c PROPERTIES COMPILE_OPTIONS "-fira-loop-pressure;-mtext-section-literals;-mno-target-align")\n'
    cchanged+='set_source_files_properties(un/uzenet_coproc_cpu.c PROPERTIES COMPILE_OPTIONS "-fira-loop-pressure;-mtext-section-literals;-mno-target-align")\n'
    cchanged+='set_source_files_properties(un/un_oob.c un/un_room_core.c un/un_voice_core.c PROPERTIES COMPILE_OPTIONS "-fira-loop-pressure;-mno-target-align")\n'
    cchanged+='set_source_files_properties(un/un_boot6_host.c un/un_endpoint.c un/un_session.c un/un_direct.c un/un_pace.c un/un_game.c un/un_client.c un/un_relay.c un/un_scores.c un/un_wire.c un/un_boot_pace.c un/un_boot_stream.c un/un_services.c un/un_mux_core.c interface/uart/at_uart_task.c PROPERTIES COMPILE_OPTIONS "-mno-target-align")\n'
    cchanged+='if(CONFIG_ESPTOOLPY_FLASHSIZE_1MB)\nset_source_files_properties(un/uzenet_coproc.c PROPERTIES COMPILE_OPTIONS "-fira-loop-pressure;-fno-tree-loop-im;-mtext-section-literals;-mno-target-align")\nendif()\n'
    cchanged=cchanged.replace('idf_component_register(SRCS ${srcs}',
        'if(CONFIG_UN_SMALL_ALLOC)\nlist(APPEND srcs un/un_small_alloc.cpp)\nendif()\nif(CONFIG_UN_UART0_FAST)\nlist(APPEND srcs un/un_uart0_fast.S)\nendif()\nlist(APPEND srcs un/un_coproc_asm_xtensa.S un/un_at17_xtensa.S)\nif(CONFIG_UN_COPROC)\nlist(APPEND srcs un/un_compact_crypto_xtensa.S)\nendif()\n\nidf_component_register(SRCS ${srcs}')
    cchanged+='set_source_files_properties(un/un_coproc_asm_xtensa.S PROPERTIES COMPILE_OPTIONS "-Wa,--text-section-literals;-Wa,--longcalls;-Wa,--no-target-align")\n'
    cchanged+='set_source_files_properties(un/un_at17_xtensa.S PROPERTIES COMPILE_OPTIONS "-Wa,--text-section-literals;-Wa,--longcalls;-Wa,--no-target-align")\n'
    cchanged+='if(CONFIG_UN_COPROC)\nset_source_files_properties(un/un_compact_crypto_xtensa.S PROPERTIES COMPILE_OPTIONS "-Wa,--text-section-literals;-Wa,--longcalls;-Wa,--no-target-align")\nendif()\n'
    cchanged+='\nif(CONFIG_UN_SMALL_ALLOC)\ntarget_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,-u,un_small_alloc")\nendif()\n'
if not c3:
    # at_cmd_parse(input,length,record) copies its input before returning.
    # Keep the private parser adapter restricted to this verified archive ABI.
    for name,expected in {
        'libesp8266_at_core.a':'8d77312a4c29589e3be0875772abf58dda4c64fe1def48fafe8b066932a5bac9',
        'libesp8266_at_core_silence.a':'390d0c2f8a473892a2f140f8c9b7e0d622663afe79c5e18630655df261714134',
    }.items():
        assert digest((tree/'components/at/lib'/name).read_bytes())==expected, 'Unverified AT parser ABI: '+name
    # un_beacon_trace.inc re-arms the station beacon timer at fixed offsets.
    assert digest((tree/'esp-idf/components/esp8266/lib/libnet80211.a').read_bytes())=='e188b3ca0475f71ff8043216b9b169193761d471899a9461d6a86c7a908a5fab', 'Unverified libnet80211 station layout'
    # un_uart0_fast.S wraps phy_wakeup_rf / lmac_check_ac / wdev_hw_mac_reset.
    assert digest((tree/'esp-idf/components/esp8266/lib/libphy.a').read_bytes())=='dee7fcba1d639d3d9ef34f661b6f81f48a3abdff035b4852b61d776f26da237c', 'Unverified libphy archive'
    assert digest((tree/'esp-idf/components/esp8266/lib/libpp.a').read_bytes())=='2503786d3858558794c750f2793c5852b9c1ba1bbd378af4a1d15c079272207d', 'Unverified libpp archive'
    cchanged+='\nif(CONFIG_UN_ENABLE)\ntarget_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=at_cmd_parse" "-Wl,-u,__wrap_at_cmd_parse")\n'
    for name in ('esp_wifi_set_mode','esp_wifi_set_storage','esp_smartconfig_start','esp_smartconfig_stop','esp_wifi_wps_enable','esp_wifi_wps_disable','esp_wifi_wps_start','esp_wifi_scan_start'):
        cchanged+='target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap='+name+'" "-Wl,-u,__wrap_'+name+'")\n'
    # un_at17.c (ESP8266 only): AT 1.7 _CUR/_DEF names over the stock handlers.
    cchanged+='if(CONFIG_IDF_TARGET_ESP8266)\n'
    for name in ('at_cmd_process','at_sys_store_mode_is_flash','at_nvm_sys_msg_set','at_port_print','esp_at_get_para_as_digit'):
        cchanged+='target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap='+name+'" "-Wl,-u,__wrap_'+name+'")\n'
    cchanged+='endif()\n'
    cchanged+='if(CONFIG_UN_DATA_LIVENESS)\ntarget_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=ieee80211_deliver_data" "-Wl,-u,__wrap_ieee80211_deliver_data")\nendif()\n'
    # un_saved_link.inc: the boot start of the saved link and the socket
    # task's "reconnect" timer, both in the hash-checked AT core above.
    cchanged+='if(CONFIG_UN_DEFERRED_LINK)\n'
    for name in ('at_trans_client_init','xTimerCreate'):
        cchanged+='target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap='+name+'" "-Wl,-u,__wrap_'+name+'")\n'
    # un_crash.inc (ESP8266 only): the SDK panic handler and esp_restart.
    # un_saved_link.inc (ESP8266 only): preserve uzenet/link across AT+RESTORE.
    cchanged+='if(CONFIG_IDF_TARGET_ESP8266)\n'
    for name in ('panicHandler','esp_restart','at_nvm_restore','app_main'):
        cchanged+='target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap='+name+'" "-Wl,-u,__wrap_'+name+'")\n'
    cchanged+='endif()\nendif()\n'
    cchanged+='if(CONFIG_UN_BEACON_TRACE)\n'
    for name in ('esf_rx_buf_alloc','lmacRxDone','ieee80211_parse_beacon','ieee80211_send_probereq'):
        cchanged+='target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap='+name+'" "-Wl,-u,__wrap_'+name+'")\n'
    cchanged+='endif()\n'
    cchanged+='if(CONFIG_UN_COPROC)\n'
    for name in ('SHA1Transform','SHA1Init','SHA1Update','SHA1Final','sha1_vector',
                 'MD5Init','MD5Update','MD5Final','md5_vector',
                 'aes_encrypt_init','aes_encrypt','aes_encrypt_deinit',
                 'mbedtls_aes_setkey_enc','mbedtls_aes_setkey_dec',
                 'mbedtls_internal_aes_encrypt','mbedtls_internal_aes_decrypt',
                 'mbedtls_aes_crypt_ecb','mbedtls_aes_crypt_cbc','mbedtls_aes_crypt_ctr'):
        cchanged+='target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap='+name+'" "-Wl,-u,__wrap_'+name+'")\n'
    cchanged+='if(NOT CONFIG_AT_EAP_COMMAND_SUPPORT)\ntarget_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=at_release_wpa2" "-Wl,-u,__wrap_at_release_wpa2")\nendif()\n'
    cchanged+='endif()\n'
    cchanged+='if(CONFIG_UN_UART_PATH_TRACE)\n'
    for name in ('at_transparent_transmit','lwip_send'):
        cchanged+='target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap='+name+'" "-Wl,-u,__wrap_'+name+'")\n'
    cchanged+='if(CONFIG_UN_UART_HANDOFF_FIX)\ntarget_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=at_transparent_transmit_preprocess" "-Wl,-u,__wrap_at_transparent_transmit_preprocess")\nendif()\nendif()\n'
    cchanged+='if(CONFIG_UN_UART0_FAST)\n'
    cchanged+='set_source_files_properties(un/un_uart0_fast.S PROPERTIES COMPILE_OPTIONS "-Wa,--text-section-literals;-Wa,--longcalls")\n'
    for name in ('_xt_isr_attach','uart_driver_install','uart_intr_config','uart_set_baudrate',
                 'uart_read_bytes','uart_get_buffered_data_len','uart_flush_input','uart_flush',
                 'uart_write_bytes','uart_tx_chars','uart_wait_tx_done','un_uart_tx_headroom',
                 'esp_at_device_ops_regist','esp_at_custom_ops_regist',
                 'at_transparent_transmit_preprocess','at_transparent_transmit',
                 'vPortETSIntrLock','vPortETSIntrUnlock',
                 'phy_wakeup_rf','lmac_check_ac','wdev_hw_mac_reset'):
        cchanged+='target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap='+name+'" "-Wl,-u,__wrap_'+name+'")\n'
    cchanged+='endif()\nendif()\n'
assert normalize(cpath.read_text()) in (normalize(coriginal),normalize(cchanged)) or digest(cpath.read_bytes())==previous.get('main/CMakeLists.txt')
def write_changed(path,text):
    # Preserve timestamps for identical CMake/Kconfig files; otherwise each
    # overlay application needlessly reconfigures the entire pinned SDK.
    if not path.exists() or path.read_text()!=text:path.write_text(text)
tls_relative='esp-idf/components/esp-tls/esp_tls.c'
tls_changed=None
trace_relative='esp-idf/components/freertos/port/esp8266/include/freertos/FreeRTOSConfig.h'
trace_changed=None
tcp_relative='esp-idf/components/lwip/lwip/src/core/tcp.c'
tcp_changed=None
startup_patches={}
if not c3:
    sdk=tree/'esp-idf'
    assert subprocess.check_output(['git','-C',str(sdk),'rev-parse','HEAD'],text=True).strip()==lock['sdk_commit']
    tls_original=subprocess.check_output(['git','-C',str(sdk),'show','HEAD:'+tls_relative.removeprefix('esp-idf/')]).decode()
    signature='int esp_tls_conn_new_sync(const char *hostname, int hostlen, int port, const esp_tls_cfg_t *cfg, esp_tls_t *tls)'
    anchor='static esp_err_t create_ssl_handle('
    assert tls_original.count(anchor)==tls_original.count(signature)==1
    tls_changed=normalize(tls_original).replace(anchor,
        'extern void un_ssl_timing_mark(const void *, unsigned, int) __attribute__((weak));\n'
        'extern void un_ssl_failure_mark(const void *, int, int, int, int, int, int, int) __attribute__((weak));\n'
        'extern const char *un_link_tls_cn(void) __attribute__((weak));\n'
        '#define UN_SSL_MARK(t,s,r) do { if (un_ssl_timing_mark) un_ssl_timing_mark(t,s,r); } while (0)\n\n'+anchor)
    anchor='    int fd = socket(addrinfo->ai_family,'
    assert tls_changed.count(anchor)==1
    tls_changed=tls_changed.replace(anchor,'    UN_SSL_MARK(tls, 1, 0);\n'+anchor)
    anchor='        esp_ret = create_ssl_handle(hostname, hostlen, cfg, tls);'
    assert tls_changed.count(anchor)==1
    tls_changed=tls_changed.replace(anchor,'        UN_SSL_MARK(tls, 2, 0);\n'+anchor)
    tls_changed=tls_changed.replace(signature,'static '+signature.replace('esp_tls_conn_new_sync','un_ssl_conn_new_sync'),1)
    anchor='int esp_tls_conn_new_async('
    assert tls_changed.count(anchor)==1
    tls_changed=tls_changed.replace(anchor,signature+"""
{
    if (cfg) UN_SSL_MARK(tls, 0, 0);
    esp_tls_cfg_t un_cfg_copy;
    if (cfg && un_link_tls_cn) {
        const char *cn = un_link_tls_cn();
        if (cn && cn[0]) {
            un_cfg_copy = *cfg;
            un_cfg_copy.common_name = cn;
            cfg = &un_cfg_copy;
        }
    }
    int result = un_ssl_conn_new_sync(hostname, hostlen, port, cfg, tls);
    if (cfg && result != 1 && tls && un_ssl_failure_mark) {
        int state = -1;
#ifdef CONFIG_ESP_TLS_USING_MBEDTLS
        state = tls->ssl.MBEDTLS_PRIVATE(state);
#endif
        esp_tls_error_handle_t e = tls->error_handle;
        un_ssl_failure_mark(tls, result, e ? e->last_error : 0,
            e ? e->esp_tls_error_code : 0, e ? e->esp_tls_flags : 0,
            tls->conn_state, state, errno);
    }
    if (cfg) UN_SSL_MARK(tls, 3, result);
    return result;
}

"""+anchor)
    from failure_overlay import patch_plain,patch_mbedtls
    tls_changed=patch_plain(tls_changed)
    from close_overlay import patch_tls_delete,patch_sockets
    from tls_lifetime_overlay import patch_mbedtls_delete,patch_malloc_failure
    tls_changed=patch_tls_delete(tls_changed)
    path=tree/tls_relative
    assert normalize(path.read_text()) in (normalize(tls_original),tls_changed) or digest(path.read_bytes())==previous.get(tls_relative), 'Local TLS changes: refusing overwrite'
    write_changed(path,tls_changed)
    lwip=tree/'esp-idf/components/lwip/lwip'
    expected=subprocess.check_output(['git','-C',str(sdk),'ls-tree','HEAD','components/lwip/lwip'],text=True).split()[2]
    assert subprocess.check_output(['git','-C',str(lwip),'rev-parse','HEAD'],text=True).strip()==expected
    tcp_original=subprocess.check_output(['git','-C',str(lwip),'show','HEAD:src/core/tcp.c']).decode()
    anchor='    pcb->prio = prio;'
    assert normalize(tcp_original).count(anchor)==1
    tcp_changed=normalize(tcp_original).replace(anchor,anchor+'\n#ifdef CONFIG_UN_LOW_LATENCY\n    /* All outgoing and accepted TCP sockets start with Nagle disabled. */\n    tcp_nagle_disable(pcb);\n#endif')
    anchor='  struct tcp_pcb *pcb;\n\nagain:'
    assert tcp_changed.count(anchor)==1
    tcp_changed=tcp_changed.replace(anchor,'''  struct tcp_pcb *pcb;
#if defined(CONFIG_UN_LOW_LATENCY) && defined(LWIP_RAND)
  /* Boot-time entropy can repeat before Wi-Fi starts. Select at allocation
     time to avoid old remote/NAT tuples after a hard ESP reset. The existing
     full-list collision check and bounded exhaustive search remain below. */
  tcp_port = TCP_ENSURE_LOCAL_PORT_RANGE(LWIP_RAND());
#endif

again:''')
    from tcp_failure_overlay import patch_abort,patch_reset
    from tcp_wnd_overlay import patch_tcp_wnd,patch_tcp_wnd_input
    tcp_changed=patch_tcp_wnd(patch_abort(tcp_changed))
    timer_anchor='tcp_tmr(void)\n{\n'
    assert tcp_changed.count(timer_anchor)==1
    tcp_changed=tcp_changed.replace(timer_anchor,timer_anchor+'''#ifdef CONFIG_UN_UART_PATH_TRACE
  extern void un_uart_trace_tcp_timer(void);
  un_uart_trace_tcp_timer();
#endif
''',1)
    path=tree/tcp_relative
    assert normalize(path.read_text()) in (normalize(tcp_original),tcp_changed) or digest(path.read_bytes())==previous.get(tcp_relative), 'Local lwIP changes: refusing overwrite'
    write_changed(path,tcp_changed)
    def startup_patch(repo,relative,key,transform):
        original=subprocess.check_output(['git','-C',str(repo),'show','HEAD:'+relative]).decode()
        updated=transform(normalize(original));path=tree/key
        assert normalize(path.read_text()) in (normalize(original),updated) or digest(path.read_bytes())==previous.get(key), 'Local startup diagnostic source changes: '+key
        write_changed(path,updated);startup_patches[key]=updated
    from failure_overlay import patch_transport
    startup_patch(sdk,'components/newlib/src/esp_malloc.c',
                  'esp-idf/components/newlib/src/esp_malloc.c',patch_malloc_failure)
    from stream_overlay import patch_heap,patch_uart
    startup_patch(sdk,'components/heap/src/esp_heap_caps.c',
                  'esp-idf/components/heap/src/esp_heap_caps.c',patch_heap)
    # The flash cache is direct-mapped (16 KB): the coprocessor's inner loops go
    # first in flash, in an order in which those that run together do not share
    # cache lines. Names without a match do nothing.
    def order_text(text):
        names=[l for l in (ROOT/'firmware/un_text_order.txt').read_text().split('\n') if l and l[0]!='#']
        anchor='    mapping[flash_text]\n'
        assert text.count(anchor)==1
        return text.replace(anchor,''.join('    *(.literal.%s .text.%s)\n'%(n,n) for n in names)+'\n'+anchor)
    startup_patch(sdk,'components/esp8266/ld/esp8266.project.ld.in',
                  'esp-idf/components/esp8266/ld/esp8266.project.ld.in',order_text)
    startup_patch(sdk,'components/esp8266/driver/uart.c',
                  'esp-idf/components/esp8266/driver/uart.c',patch_uart)
    from rx_path_overlay import patch_adapter,patch_tcp_input,patch_socket_rx,patch_wlan
    startup_patch(lwip,'src/api/sockets.c',
                  'esp-idf/components/lwip/lwip/src/api/sockets.c',lambda s:patch_socket_rx(patch_sockets(s)))
    startup_patch(sdk,'components/lwip/port/esp8266/netif/wlanif.c',
                  'esp-idf/components/lwip/port/esp8266/netif/wlanif.c',patch_wlan)
    startup_patch(sdk,'components/tcp_transport/transport_ssl.c',
                  'esp-idf/components/tcp_transport/transport_ssl.c',patch_transport)
    def patch_station_rx_filter(source):
        source=source.replace('    void                *buffer;\n', '    void                *buffer;\n#ifdef CONFIG_UN_NETWORK_BENCH\n    uint32_t bench_at;\n    uint8_t bench_sta;\n#endif\n',1)
        anchor='    if (pa->eb) {'
        assert source.count(anchor)==1
        source=source.replace(anchor,'''#ifdef CONFIG_UN_NETWORK_BENCH
    extern void un_network_bench_free(uint32_t, int) __attribute__((weak));
    if (pa->bench_sta && un_network_bench_free) un_network_bench_free(pa->bench_at, pa->eb != NULL);
#endif
'''+anchor,1)
        anchor='    p = os_malloc(sizeof(struct tcpip_adapter_pbuf));'
        assert source.count(anchor)==1
        source=source.replace(anchor,'''    extern int un_rx_eb_release_copy(void) __attribute__((weak));
    void *un_orig_eb = eb, *un_copy = NULL;
#ifdef CONFIG_UN_NETWORK_BENCH
    extern int un_network_bench_copy(void) __attribute__((weak));
    extern uint32_t un_network_bench_rx(uint16_t, int) __attribute__((weak));
    extern void un_network_bench_alloc_fail(int) __attribute__((weak));
    void *original_eb = eb, *owned_copy = NULL;
#endif
'''+anchor,1)
        anchor='    // PBUF_RAW means payload = (char *)aio->pbuf + offset(=0)'
        source=source.replace(anchor,'''#ifdef CONFIG_UN_NETWORK_BENCH
    if (netif == esp_netif[ESP_IF_WIFI_STA] && eb && un_network_bench_copy && un_network_bench_copy()) {
        owned_copy = os_malloc(len);
        if (!owned_copy) {
            if (un_network_bench_alloc_fail) un_network_bench_alloc_fail(1);
            goto pbuf_err;
        }
        memcpy(owned_copy, buffer, len);buffer = owned_copy;eb = NULL;
    }
#endif
    if (netif == esp_netif[ESP_IF_WIFI_STA] && eb && un_rx_eb_release_copy && un_rx_eb_release_copy()) {
        un_copy = os_malloc(len);
        if (un_copy) {
            memcpy(un_copy, buffer, len);
            buffer = un_copy;
            eb = NULL;
        }
    }
'''+anchor,1)
        anchor='    ethernetif_input(netif, pbuf);'
        assert source.count(anchor)==1
        source=source.replace(anchor,'''#ifdef CONFIG_UN_NETWORK_BENCH
    p->bench_sta = netif == esp_netif[ESP_IF_WIFI_STA];
    if (p->bench_sta && un_network_bench_rx) p->bench_at = un_network_bench_rx(len, eb != NULL);
    else p->bench_at = 0;
    /* Do not release driver ownership until every allocation has succeeded.
     * Failure still returns the untouched original buffer to the driver. */
    if (owned_copy) esp_wifi_internal_free_rx_buffer(original_eb);
#endif
    if (un_copy) esp_wifi_internal_free_rx_buffer(un_orig_eb);
'''+anchor,1)
        source=source.replace('pbuf_err:\n    os_free(p);','''pbuf_err:
    if (un_copy) os_free(un_copy);
#ifdef CONFIG_UN_NETWORK_BENCH
    if (owned_copy) os_free(owned_copy);
#endif
    os_free(p);''',1)
        source=source.replace('no_mem:\n    return -ENOMEM;','''no_mem:
#ifdef CONFIG_UN_NETWORK_BENCH
    if (netif == esp_netif[ESP_IF_WIFI_STA] && un_network_bench_alloc_fail) un_network_bench_alloc_fail(0);
#endif
    return -ENOMEM;''',1)
        anchor='static int tcpip_adapter_sta_recv_cb(void *buffer, uint16_t len, void *eb)\n{\n'
        assert source.count(anchor)==1
        declaration=('extern bool un_rx_filter_input(const void *, uint16_t) __attribute__((weak));\n\n')
        replacement=declaration+anchor+'''    /* Station-only ingress filter, before pbuf allocation or TCP/IP queueing.
     * Success consumes the original buffer exactly once, like the pbuf path. */
    if (un_rx_filter_input && un_rx_filter_input(buffer, len)) {
        if (eb) esp_wifi_internal_free_rx_buffer(eb);
        else os_free(buffer);
        return 0;
    }
'''
        return source.replace(anchor,replacement)
    startup_patch(sdk,'components/tcpip_adapter/tcpip_adapter_lwip.c',
                  'esp-idf/components/tcpip_adapter/tcpip_adapter_lwip.c',lambda s:patch_adapter(patch_station_rx_filter(s)))
    def patch_tcp_output_iram(source):
        source=patch_reset(source)
        source='''#include "sdkconfig.h"
#ifdef CONFIG_UN_NETWORK_BENCH_IRAM
#include "esp_attr.h"
#define UN_NB_TCP_IRAM IRAM_ATTR
#else
#define UN_NB_TCP_IRAM
#endif
'''+source
        for name in ('tcp_output','tcp_send_empty_ack','tcp_enqueue_flags'):
            anchor='\n'+name+'('
            assert source.count(anchor)==1
            source=source.replace(anchor,'\nUN_NB_TCP_IRAM '+name+'(',1)
        return source
    startup_patch(lwip,'src/core/tcp_out.c','esp-idf/components/lwip/lwip/src/core/tcp_out.c',patch_tcp_output_iram)
    def patch_tcp_dupack(source):
        anchor='''      if (!found_dupack) {
        pcb->dupacks = 0;
      }'''
        assert source.count(anchor)==1
        return source.replace(anchor,'''      if (!found_dupack) {
#ifdef CONFIG_UN_LOW_LATENCY
        /* RFC5681 3.2: intervening ACKs that do not advance SND.UNA must
         * not erase three real duplicate ACKs. Continuous reverse audio
         * otherwise resets this count between each pure duplicate ACK,
         * delaying lost UART feedback until the retransmission timeout.
         * Data-bearing ACKs are never counted as additional duplicates. */
        if (tcplen == 0 || ackno != pcb->lastack ||
            (flags & (TCP_SYN | TCP_FIN | TCP_RST)) ||
            pcb->snd_wl2 + pcb->snd_wnd != right_wnd_edge || pcb->rtime < 0)
#endif
          pcb->dupacks = 0;
      }''',1)
    def patch_tcp_gap_ack(source):
        # Sample before the overlap trimming below can empty the queue.
        anchor='''#if TCP_QUEUE_OOSEQ
        /* Received in-sequence data, adjust ooseq data if:'''
        assert source.count(anchor)==1
        source=source.replace(anchor,'''#if defined(CONFIG_UN_LOW_LATENCY) && TCP_QUEUE_OOSEQ
        const u8_t un_fills_gap = pcb->ooseq != NULL;
#endif
'''+anchor,1)
        anchor='''        /* Acknowledge the segment(s). */
        tcp_ack(pcb);
'''
        assert source.count(anchor)==1
        return source.replace(anchor,'''        /* Acknowledge the segment(s). */
#if defined(CONFIG_UN_LOW_LATENCY) && TCP_QUEUE_OOSEQ
        /* RFC5681 4.2: acknowledge at once when a segment fills all or part
         * of a gap. The sender is in loss recovery and often cannot send a
         * second segment, so a delayed ACK stalls every lost packet for up
         * to TCP_TMR_INTERVAL. Ordinary in-order data keeps delayed ACKs. */
        if (un_fills_gap) {
          tcp_ack_now(pcb);
        } else
#endif
        tcp_ack(pcb);
''',1)
    startup_patch(lwip,'src/core/tcp_in.c',
                  'esp-idf/components/lwip/lwip/src/core/tcp_in.c',lambda s:patch_tcp_wnd_input(patch_tcp_input(patch_tcp_gap_ack(patch_tcp_dupack(s)))))
    def patch_mbedtls_tls(source):
        signature='int mbedtls_ssl_handshake_step(mbedtls_ssl_context *ssl)'
        assert source.count(signature)==1
        source=source.replace(signature,'static '+signature.replace('mbedtls_ssl_handshake_step','un_mbedtls_ssl_handshake_step'),1)
        anchor='int mbedtls_ssl_handshake(mbedtls_ssl_context *ssl)'
        assert source.count(anchor)==1
        wrapper='''#ifdef CONFIG_UN_STARTUP_TRACE
extern void un_tls_phase_mark(const void *, unsigned, int) __attribute__((weak));
#endif
int mbedtls_ssl_handshake_step(mbedtls_ssl_context *ssl)
{
#ifdef CONFIG_UN_STARTUP_TRACE
    unsigned state = ssl ? ssl->state : 0;
    if (un_tls_phase_mark && ssl) un_tls_phase_mark(ssl, state, 0);
#endif
    int result = un_mbedtls_ssl_handshake_step(ssl);
#ifdef CONFIG_UN_STARTUP_TRACE
    if (un_tls_phase_mark && ssl) un_tls_phase_mark(ssl, state, 1);
#endif
    return result;
}

'''
        return source.replace(anchor,wrapper+anchor,1)
    mbed=tree/'esp-idf/components/mbedtls/mbedtls_v3/mbedtls'
    expected=subprocess.check_output(['git','-C',str(sdk),'ls-tree','HEAD','components/mbedtls/mbedtls_v3/mbedtls'],text=True).split()[2]
    assert subprocess.check_output(['git','-C',str(mbed),'rev-parse','HEAD'],text=True).strip()==expected
    startup_patch(mbed,'library/ssl_tls.c','esp-idf/components/mbedtls/mbedtls_v3/mbedtls/library/ssl_tls.c',patch_mbedtls_tls)
    def patch_sdk_mbedtls(source):
        vanchor='''    int flags;
    char buf[100];
    if ((flags = mbedtls_ssl_get_verify_result(&tls->ssl)) != 0) {
        ESP_LOGI(TAG, "Failed to verify peer certificate!");
        ESP_INT_EVENT_TRACKER_CAPTURE(tls->error_handle, ERR_TYPE_MBEDTLS_CERT_FLAGS, flags);
        bzero(buf, sizeof(buf));
        mbedtls_x509_crt_verify_info(buf, sizeof(buf), "  ! ", flags);
        ESP_LOGI(TAG, "verification info: %s", buf);'''
        assert source.count(vanchor)==1
        source=source.replace(vanchor,'''    int flags;
#ifndef MBEDTLS_X509_REMOVE_INFO
    char buf[100];
#endif
    if ((flags = mbedtls_ssl_get_verify_result(&tls->ssl)) != 0) {
        ESP_LOGI(TAG, "Failed to verify peer certificate!");
        ESP_INT_EVENT_TRACKER_CAPTURE(tls->error_handle, ERR_TYPE_MBEDTLS_CERT_FLAGS, flags);
#ifndef MBEDTLS_X509_REMOVE_INFO
        bzero(buf, sizeof(buf));
        mbedtls_x509_crt_verify_info(buf, sizeof(buf), "  ! ", flags);
        ESP_LOGI(TAG, "verification info: %s", buf);
#endif''',1)
        anchor='    ret = mbedtls_ssl_handshake(&tls->ssl);'
        assert source.count(anchor)==1
        return patch_mbedtls_delete(patch_mbedtls(source.replace(anchor,'''#ifdef CONFIG_UN_STARTUP_TRACE
    extern void un_ssl_phase_owner(const void *, const void *) __attribute__((weak));
    if (un_ssl_phase_owner) un_ssl_phase_owner(tls, &tls->ssl);
#endif
    extern void un_tls_session_restore(const void *, void *) __attribute__((weak));
    extern void un_tls_session_save(const void *, void *) __attribute__((weak));
    extern void un_tls_session_fail(const void *) __attribute__((weak));
    if (un_tls_session_restore) un_tls_session_restore(tls, &tls->ssl);
'''+anchor+'''
    if (ret == 0) {
        if (un_tls_session_save) un_tls_session_save(tls, &tls->ssl);
    } else if (ret != ESP_TLS_ERR_SSL_WANT_READ && ret != ESP_TLS_ERR_SSL_WANT_WRITE) {
        if (un_tls_session_fail) un_tls_session_fail(tls);
    }''',1)))
    startup_patch(sdk,'components/esp-tls/esp_tls_mbedtls.c','esp-idf/components/esp-tls/esp_tls_mbedtls.c',patch_sdk_mbedtls)
    from tls_buffer_overlay import patch_dynamic_tx,retain_application_tx
    startup_patch(sdk,'components/mbedtls/mbedtls_v3/port/dynamic/esp_mbedtls_dynamic_impl.c',
                  'esp-idf/components/mbedtls/mbedtls_v3/port/dynamic/esp_mbedtls_dynamic_impl.c',
                  lambda s:retain_application_tx(patch_dynamic_tx(s)))
    def patch_exp_speed(source):
        anchor='#include "common.h"'
        assert source.count(anchor)==1
        return source.replace(anchor,anchor+'\n#ifdef CONFIG_UN_CRYPTO_SPEED\n#pragma GCC optimize ("O2")\n#endif',1)
    startup_patch(sdk,'components/mbedtls/mbedtls_v3/port/esp_bignum.c','esp-idf/components/mbedtls/mbedtls_v3/port/esp_bignum.c',patch_exp_speed)
    def patch_dhcp_trace(source):
        anchor='  if (new_state != dhcp->state) {'
        assert source.count(anchor)==1
        return source.replace(anchor,anchor+'''
#ifdef CONFIG_UN_STARTUP_TRACE
    extern void un_dhcp_phase_mark(unsigned) __attribute__((weak));
    if (un_dhcp_phase_mark) un_dhcp_phase_mark(new_state);
#endif''',1)
    startup_patch(lwip,'src/core/ipv4/dhcp.c','esp-idf/components/lwip/lwip/src/core/ipv4/dhcp.c',patch_dhcp_trace)
    def patch_early_wifi_policy(source):
        anchor='    esp_err_t result = esp_wifi_init_internal(config);'
        assert source.count(anchor)==1
        source=source.replace(anchor,'''#ifdef CONFIG_UN_NETWORK_BENCH
    extern void un_network_bench_config(void *) __attribute__((weak));
    wifi_init_config_t bench_config = *config;
    if (un_network_bench_config) un_network_bench_config(&bench_config);
    config = &bench_config;
#endif
'''+anchor,1)
        anchor='    result = tcpip_adapter_set_default_wifi_handlers();'
        assert source.count(anchor)==1
        end='    return result;\n}'
        at=source.index(anchor);prefix=source[:at];tail=source[at:]
        assert tail.count(end)>=1
        tail=tail.replace(end,'''#ifdef CONFIG_UN_LOW_LATENCY
    extern void un_wifi_init_complete(void) __attribute__((weak));
    if (result == ESP_OK && un_wifi_init_complete) un_wifi_init_complete();
#endif
'''+end,1)
        return prefix+tail
    startup_patch(sdk,'components/esp8266/source/esp_wifi.c','esp-idf/components/esp8266/source/esp_wifi.c',patch_early_wifi_policy)
    trace_original=subprocess.check_output(['git','-C',str(sdk),'show','HEAD:'+trace_relative.removeprefix('esp-idf/')]).decode()
    anchor='#include <stdlib.h>'
    assert trace_original.count(anchor)==1
    trace_changed=normalize(trace_original).replace(anchor,anchor+'''
#include <stdint.h>
#ifdef CONFIG_UN_MAC_BENCH
/* Counts scheduler entries only; no calls, timestamps or task selection change. */
extern volatile uint32_t un_mac_switches;
#define traceTASK_SWITCHED_OUT() (++un_mac_switches)
#endif''')
    path=tree/trace_relative
    assert normalize(path.read_text()) in (normalize(trace_original),trace_changed) or digest(path.read_bytes())==previous.get(trace_relative), 'Local scheduler header changes: refusing overwrite'
    write_changed(path,trace_changed)
if not c3:
    from feature_overlay import install
    install(ROOT,sdk,lwip,startup_patch)
    from user_ota_overlay import patch_user_ota, patch_ciupdate_ota
    startup_patch(tree,'components/at/src/at_user_cmd.c','components/at/src/at_user_cmd.c',patch_user_ota)
    startup_patch(tree,'components/at/src/at_ota_cmd.c','components/at/src/at_ota_cmd.c',patch_ciupdate_ota)
    def patch_wpa_cmake(source):
        a='    CONFIG_WPA3_SAE\n'
        assert source.count(a)==1
        return source.replace(a,'')+'\nif(CONFIG_ESP8266_WIFI_ENABLE_WPA3_SAE)\ntarget_compile_definitions(${COMPONENT_LIB} PRIVATE CONFIG_WPA3_SAE)\nendif()\n'
    startup_patch(sdk,'components/wpa_supplicant/CMakeLists.txt','esp-idf/components/wpa_supplicant/CMakeLists.txt',patch_wpa_cmake)
    def patch_wpa3_hdr(source):
        a='    wpa_cb->wpa3_parse_sae_msg = NULL;\n}'
        assert source.count(a)==1
        return source.replace(a,a+'\nstatic inline void esp_wpa3_free_sae_data(void) {}')
    startup_patch(sdk,'components/wpa_supplicant/src/esp_supplicant/esp_wpa3_i.h','esp-idf/components/wpa_supplicant/src/esp_supplicant/esp_wpa3_i.h',patch_wpa3_hdr)
    def patch_wpa_x509_info(source):
        a='\tchar dump_buffer[1024];\n\n\tmbedtls_x509_crt_verify_info(dump_buffer, 1024, "  ! ", flags );\n\twpa_printf(MSG_ERROR, "%s", dump_buffer);'
        assert source.count(a)==1
        return source.replace(a,'#ifndef MBEDTLS_X509_REMOVE_INFO\n'+a+'\n#else\n\t(void)flags;\n#endif',1)
    startup_patch(sdk,'components/wpa_supplicant/src/crypto/crypto_mbedtls-rsa.c','esp-idf/components/wpa_supplicant/src/crypto/crypto_mbedtls-rsa.c',patch_wpa_x509_info)
    def patch_openssl_x509_info(source):
        a='    ret = mbedtls_x509_crt_info(buf, X509_INFO_STRING_LENGTH - 1, "", x509_crt);'
        assert source.count(a)==1
        return source.replace(a,'#ifndef MBEDTLS_X509_REMOVE_INFO\n'+a+'\n#else\n    ret = -1;\n#endif',1)
    startup_patch(sdk,'components/openssl/platform/ssl_pm.c','esp-idf/components/openssl/platform/ssl_pm.c',patch_openssl_x509_info)
write_changed(target,normalize(changed));write_changed(kpath,normalize(kchanged));write_changed(cpath,normalize(cchanged))
for source,destination in copies.items():
    path=tree/destination;path.parent.mkdir(parents=True,exist_ok=True)
    if not path.exists() or path.read_bytes()!=(ROOT/source).read_bytes():shutil.copyfile(ROOT/source,path)
tracked=[*copies.values(),*generated,relative,'main/Kconfig','main/CMakeLists.txt']
# Source fingerprint identifies custom code, compiler-independent. The package
# also records SDK/compiler/configuration independently.
fingerprint=hashlib.sha256()
fingerprint.update((ROOT/'firmware/sdkconfig.un.defaults').read_bytes())
for source in sorted(copies):fingerprint.update(source.encode());fingerprint.update((ROOT/source).read_bytes())
if tls_changed is not None:fingerprint.update(tls_changed.encode())
if trace_changed is not None:fingerprint.update(trace_changed.encode())
if tcp_changed is not None:fingerprint.update(tcp_changed.encode())
for key,value in sorted(startup_patches.items()):fingerprint.update(key.encode());fingerprint.update(value.encode())
if not c3 and (tree/'sdkconfig').exists() and 'CONFIG_UN_MAC_BENCH=y' in (tree/'sdkconfig').read_text().splitlines():
    fingerprint.update(b'UN_MAC_BENCH=1')
if not c3 and (tree/'sdkconfig').exists() and '# CONFIG_MBEDTLS_SSL_KEEP_PEER_CERTIFICATE is not set' in (tree/'sdkconfig').read_text().splitlines():
    fingerprint.update(b'UN_TLS_RELEASE_PEER_CERT=1')
if not c3 and (tree/'sdkconfig').exists() and 'CONFIG_UN_LOW_LATENCY=y' in (tree/'sdkconfig').read_text().splitlines():
    fingerprint.update(b'UN_LOW_LATENCY=1')
if not c3 and (tree/'sdkconfig').exists() and 'CONFIG_UN_STARTUP_TRACE=y' in (tree/'sdkconfig').read_text().splitlines():
    fingerprint.update(b'UN_STARTUP_TRACE=1')
if not c3 and (tree/'sdkconfig').exists() and 'CONFIG_UN_RUNTIME_TRACE=y' in (tree/'sdkconfig').read_text().splitlines():
    fingerprint.update(b'UN_RUNTIME_TRACE=1')
if not c3 and (tree/'sdkconfig').exists() and 'CONFIG_UN_RADIO_PACING=y' in (tree/'sdkconfig').read_text().splitlines():
    fingerprint.update(b'UN_RADIO_PACING=1')
if not c3 and (tree/'sdkconfig').exists() and 'CONFIG_UN_UART_DIRECT=y' in (tree/'sdkconfig').read_text().splitlines():
    fingerprint.update(b'UN_UART_DIRECT=1')
if not c3 and (tree/'sdkconfig').exists() and 'CONFIG_UN_LAZY_CLIENT=y' in (tree/'sdkconfig').read_text().splitlines():
    fingerprint.update(b'UN_LAZY_CLIENT=1')
if not c3 and (tree/'sdkconfig').exists() and 'CONFIG_UN_CRYPTO_SPEED=y' in (tree/'sdkconfig').read_text().splitlines():
    fingerprint.update(b'UN_CRYPTO_SPEED=1')
if not c3 and (tree/'sdkconfig').exists():
    for setting in (tree/'sdkconfig').read_text().splitlines():
        if setting.startswith(('CONFIG_UN_NETWORK_BENCH','CONFIG_UN_RX_PATH_TRACE=','CONFIG_UN_RX_PATH_COPY=')):
            fingerprint.update(setting.encode())
        if setting.startswith('CONFIG_UN_BEACON_INACTIVE_SECONDS=') and setting!='CONFIG_UN_BEACON_INACTIVE_SECONDS=6':
            fingerprint.update(setting.encode())
    if 'CONFIG_UN_SMALL_ALLOC=y' in (tree/'sdkconfig').read_text().splitlines():
        fingerprint.update(b'UN_SMALL_ALLOC=1')
    if 'CONFIG_UN_NANO=y' in (tree/'sdkconfig').read_text().splitlines():
        fingerprint.update(b'UN_NANO=1')
    if 'CONFIG_UN_UART0_FAST=y' in (tree/'sdkconfig').read_text().splitlines():
        fingerprint.update(b'UN_UART0_FAST=1')
    fingerprint.update(b'AT_FW_OTA=1' if 'CONFIG_AT_OTA_SUPPORT=y' in (tree/'sdkconfig').read_text().splitlines() else b'AT_FW_OTA=0')
    for feature in ('UN_RELAY','UN_BOOT_STREAM'):
        if 'CONFIG_'+feature+'=y' not in (tree/'sdkconfig').read_text().splitlines():
            fingerprint.update((feature+'=0').encode())
build_header=tree/'main/un/un_build.h'
write_changed(build_header,'#define UN_BUILD_ID 0x'+fingerprint.hexdigest()[:8]+'UL\n')
tracked.append('main/un/un_build.h')
if tls_changed is not None:
    tracked.append(tls_relative)
if trace_changed is not None:tracked.append(trace_relative)
if tcp_changed is not None:tracked.append(tcp_relative)
tracked.extend(startup_patches)
write_changed(manifest,json.dumps({d:digest((tree/d).read_bytes()) for d in tracked},indent=2)+'\n')
print('Installed Uzenet overlay for '+args.target+'; PA7 entry pin '+('GPIO9' if c3 else 'GPIO0')+'.')
