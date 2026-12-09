#!/usr/bin/env python3
"""Real enrollment TLS + browser API approval, production client parsers and QR.
Optional emulator test renders the production VRAM through the actual Mode 80
font. It injects that VRAM for visual testing; it does not emulate ESP flashing.
"""
import argparse
import os
from pathlib import Path
import socket
import subprocess
import sys
import time

ROOT=Path(__file__).resolve().parents[1]
SERVER=ROOT.parents[1]

def run(*args):
    subprocess.run([str(x) for x in args],cwd=ROOT,check=True)

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--emulator",type=Path)
    ap.add_argument("--emulator-source",type=Path)
    args=ap.parse_args()
    if bool(args.emulator)!=bool(args.emulator_source): ap.error("supply both emulator arguments")
    out=SERVER/"build"/("browser-pairing-"+time.strftime("%Y%m%d-%H%M%S"))
    run(sys.executable,SERVER/"uzenet-api/tests/test_device_pairing.py",out)
    common=["cc","-std=gnu99","-Wall","-Wextra","-Werror","-ffunction-sections","-Itests/fake","-I."]
    parser=out/"parse-response"
    run(*common,"tests/uzenet_enroll_parser_test.c","uzenet_enroll.c","uzenet_cert.c","-Wl,--gc-sections","-o",parser)
    run(parser,out/"pair-start.bin");run(parser,out/"response.bin")
    render=out/"render-qr"
    run(*common,"-DSCREEN_TILES_H=86","-DSCREEN_TILES_V=24","tests/pair_qr_host_test.c","ui_log.c","-Wl,--gc-sections","-o",render)
    run(render,out/"pair-start.bin",out/"qr-vram.bin")
    if args.emulator:
        from PIL import Image
        import zxingcpp
        sys.path.insert(0,str(args.emulator_source.resolve()/"tools"))
        from cuzebox_api import CUzeBoxApi
        symbols={}
        for line in subprocess.check_output(["avr-nm",str(ROOT/"default/UN_TOOL.elf")],text=True).splitlines():
            p=line.split()
            if len(p)==3: symbols[p[2]]=int(p[0],16)
        run("avr-objcopy","-O","binary","-R",".eeprom",ROOT/"default/UN_TOOL.elf",out/"flash.bin")
        assert (out/"flash.bin").read_bytes()==(ROOT/"default/UN_TOOL.UZE").read_bytes()[512:]
        with socket.socket() as sock: sock.bind(("127.0.0.1",0));port=sock.getsockname()[1]
        with (out/"emulator.log").open("w") as log:
            proc=subprocess.Popen([str(args.emulator.resolve()),"--headless","--paused","--api-port",str(port),str(ROOT/"default/UN_TOOL.UZE")],cwd=out,env=dict(os.environ,SDL_VIDEODRIVER="dummy",SDL_AUDIODRIVER="dummy"),stdout=log,stderr=subprocess.STDOUT)
            api=CUzeBoxApi(port=port)
            try:
                api.wait_ready(20); api.command("RUN_FRAMES 800");api.wait_run_complete(50)
                # Hold UP to leave the menu in its input-release loop while the
                # production renderer output is displayed by real AVR video code.
                api.command("SET_INPUT 0 16 600");api.command("RUN_FRAMES 10");api.wait_run_complete(10)
                data=(out/"qr-vram.bin").read_bytes(); address=symbols["vram"]&4095
                for i in range(0,len(data),64):
                    result=api.command("WRITE_MEM SRAM "+str(address+i)+" "+" ".join(map(str,data[i:i+64])))
                    assert result.get("ok") and result["written"]==len(data[i:i+64])
                api.command("RUN_FRAMES 2");api.wait_run_complete(10)
                assert api.command("SCREENSHOT "+str(out/"qr-emulator.png")).get("ok")
            finally:
                api.close();proc.terminate();proc.wait(timeout=10)
        decoded=zxingcpp.read_barcode(Image.open(out/"qr-emulator.png"))
        response=(out/"pair-start.bin").read_bytes()
        expected=response[61:126].split(b"\0")[0].decode()+"#"+response[10:18].decode()
        assert decoded is not None and decoded.text==expected
        print("PASS: QR decoded from actual Mode 80 emulator rendering")
    (out/"RESULT.txt").write_text("PASS: real TLS pairing and browser approval API; production C response/credential parser and QR renderer. Hardware flashing and full AVR provisioning not tested.\n")
    print("Evidence:",out)

if __name__=="__main__": main()
