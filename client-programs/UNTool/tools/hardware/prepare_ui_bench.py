#!/usr/bin/env python3
"""Generate instrumented copies of production startup/installer sources.

Production source files are unchanged. Snapshots replace only the stable input
waits. Installer's verified preflight is accepted under the bench's host-side
backup guard; no validation, recovery, UART or timing paths are substituted.
"""
import argparse
import hashlib
import json
from pathlib import Path


def replace_once(text,old,new):
    if text.count(old)!=1:raise ValueError('Production instrumentation anchor changed: '+old)
    return text.replace(old,new,1)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--source',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    original=(a.source/'UNTool.c').read_text()
    text='#include "ui_snapshot.h"\n#define HelpStateEnabled BenchHelpDisabled\n'+original
    text=text.replace('main(void)','UnusedOriginalMain(void)')
    text=replace_once(text,'    u16 stock_choice=InputChooseABSelect();','    BenchSnapshot();\n    u16 stock_choice=BTN_B;')
    text=replace_once(text,'    u16 actions=BTN_A|BTN_B|BTN_X|BTN_SELECT;','    BenchSnapshot();\n    u16 actions=BTN_A|BTN_B|BTN_X|BTN_SELECT;')
    text+='''
int __attribute__((section(".text"))) main(void){
    BenchStart();EspUartInit();EspHwInit();EspSpiDeselect();
    EspSdMount();(void)EspToolResume();EspCfgDefaults();DiagInit(1);
    if(!UzenetConfigLoadHost(uzenet_host))strcpy_P(uzenet_host,PSTR("uzenet.us"));
    setup_start();BenchSnapshot();
}
'''
    (a.output/'startup_capture.c').write_text(text)
    (a.output/'hw_capture.c').write_text('#include "ui_snapshot.h"\n#define InputChooseAB BenchCancelAB\n'+(a.source/'esp_hw.c').read_text())
    original_install=(a.source/'installer.c').read_text()
    text='''#include "ui_snapshot.h"
#define InputChooseAB BenchConfirm
#define UiLogWait BenchSnapshot
'''+original_install
    text=replace_once(text,'install_wait(ESP_REC_SYNC_FAIL);','BenchSnapshot();')
    text=replace_once(text,'install_wait(r);','BenchSnapshot();')
    text+='''
#include "platform_sd.h"
#include "platform_spi.h"
#include "diagnostics.h"
#include "video_sync.h"
int __attribute__((section(".text"))) main(void){
    BenchStart();EspUartInit();EspHwInit();EspSpiDeselect();
    EspSdMount();(void)EspToolResume();EspCfgDefaults();DiagInit(1);
    EspUartReopen(g_cfg.at_baud);VideoSyncSetRendering(20,192);
    InstallerRun();BenchSnapshot();
}
'''
    (a.output/'installer_capture.c').write_text(text)
    (a.output/'ui-source-provenance.json').write_text(json.dumps({
      'untool_source_sha256':hashlib.sha256(original.encode()).hexdigest(),
      'installer_source_sha256':hashlib.sha256(original_install.encode()).hexdigest(),
      'instrumentation':'stable screen snapshot, single-use entry, preflight A, loader-error cancel, remote help disabled in startup fixture only',
      'production_sources_modified':False},indent=2)+'\n')


if __name__=='__main__':main()
