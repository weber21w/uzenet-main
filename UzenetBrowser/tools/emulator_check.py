#!/usr/bin/env python3
"""Execute the real AVR ROM; save native cycle PNG and measured raster evidence.

All emulator settings live in a private temporary directory. No pixels in the
proof PNG are manufactured by this script: CUzeBoxEX captures actual PORTC.
"""
from __future__ import annotations
import argparse
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]


class Api:
    def __init__(self, port):
        self.port, self.sock, self.stream = port, None, None

    def connect(self, process):
        deadline = time.monotonic()+30
        while time.monotonic()<deadline:
            if process.poll() is not None:
                raise RuntimeError("emulator exited before API startup; see emulator.log")
            try:
                self.sock = socket.create_connection(("127.0.0.1",self.port),.2)
                self.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
                self.sock.settimeout(30)
                self.stream = self.sock.makefile("rb")
                return json.loads(self.stream.readline())
            except (ConnectionError,OSError):
                time.sleep(.05)
        raise TimeoutError("emulator API did not start")

    def command(self, text):
        self.sock.sendall(text.encode()+b"\n")
        response = json.loads(self.stream.readline())
        if not response.get("ok"):
            raise RuntimeError(f"{text}: {response}")
        return response

    def wait_paused(self):
        deadline = time.monotonic()+30
        while time.monotonic()<deadline:
            state = self.command("GET_STATE")
            if state.get("paused") and not state.get("run_frames_remaining"):
                return state
            time.sleep(.01)
        raise TimeoutError("emulator did not pause")

    def run(self, frames):
        self.command(f"RUN_FRAMES {frames}")
        return self.wait_paused()

    def read(self, region, addr, count):
        data=bytearray()
        while len(data)<count:
            offset=len(data)
            address=(addr+offset)&0xfff if region=="SRAM" else addr+offset
            n=min(128,count-offset,4096-address if region=="SRAM" else count)
            data.extend(self.command(f"READ_MEM {region} {address} {n}")["values"])
        assert len(data)==count
        return bytes(data)

    def write(self, region, addr, data):
        offset=0
        while offset<len(data):
            address=(addr+offset)&0xfff if region=="SRAM" else addr+offset
            n=min(128,len(data)-offset,4096-address if region=="SRAM" else len(data))
            values=" ".join(map(str,data[offset:offset+n]))
            self.command(f"WRITE_MEM {region} {address} {values}")
            offset+=n

    def close(self):
        if self.stream:self.stream.close()
        if self.sock:self.sock.close()


def symbols(elf):
    result={}
    for line in subprocess.check_output(["avr-nm","-n",str(elf)],text=True).splitlines():
        fields=line.split()
        if len(fields)==3:
            address=int(fields[0],16)
            if fields[2]=="main" and address<0x10000:result["__main_word"]=address//2
            if 0x800000<=address<0x810000:result[fields[2]]=address-0x800000
    return result


def decode_mode5(data,palette):
    pixels=bytearray()
    for a,b,c in zip(data[0::3],data[1::3],data[2::3]):
        p6=((a>>5)&4)|((a>>2)&2)|((b>>7)&1)
        p7=((b>>1)&4)|((c>>6)&2)|((c>>3)&1)
        pixels.extend(palette[p] for p in ((a>>4)&7,a&7,(b>>4)&7,b&7,(c>>4)&7,c&7,p6,p7))
    return bytes(pixels)


def expected_line(api,d,y,palette):
    mode=d[0]&7
    addr=d[1]|(d[2]<<8)|((d[0]&128)<<9)
    if mode==7:
        data=api.read("SPIRAM",addr+y*48,48)
        fg,bg=d[3],palette[0] if d[0]&16 else d[4]
        pixels=bytes(fg if byte&(128>>bit) else bg for byte in data for bit in range(8))
        # Mode7 alternates three- and four-clock pixels (28 clocks per byte).
        expanded=b"".join(bytes((p,))*(3 if x%2==0 else 4) for x,p in enumerate(pixels))
    elif mode==5:
        pixels=decode_mode5(api.read("SPIRAM",addr+y*72,72),palette)
        expanded=b"".join(bytes((p,))*7 for p in pixels)
    else:raise AssertionError(f"unexpected row mode {mode}")
    return pixels,expanded


def beam_at(api,row):
    # SET itself resumes the guest. A second RESUME can accidentally run past
    # an already-hit breakpoint before its status reaches the client.
    api.command(f"RASTER_BREAK SET {row} 1780")
    api.wait_paused()
    result=api.command("VIDEO_BEAM READ 0 1820")
    api.command("RASTER_BREAK CLEAR")
    assert result["row_pulse"]==row,(row,result["row_pulse"])
    assert result["valid_cycles"]>=1780
    return result


def check_raster(api,names,work,first):
    api.command("VIDEO_BEAM ENABLE")
    rows=api.read("SRAM",names["browser_rows"],28*5)
    palette=api.read("SRAM",0x1000,16)
    modes={rows[i]&7 for i in range(0,len(rows),5)}
    assert modes=={5,7},f"diagnostic display must contain both image and text bands, got {modes}"
    samples=[]
    # Calibrate on glyph scanlines first. Solid image bands may repeat for
    # several neighboring lines and cannot identify the vertical origin.
    for mode in (7,5):
        eligible=[]
        for y in range(8,216):
            d=rows[(y//8)*5:(y//8+1)*5]
            if d[0]&7!=mode:continue
            pixels,expanded=expected_line(api,d,y%8,palette)
            if len(set(pixels))>1:eligible.append((y,pixels,expanded))
        assert eligible,f"mode {mode} has no nonuniform diagnostic source lines"
        samples.extend((mode,*eligible[i]) for i in sorted({0,len(eligible)//2,len(eligible)-1}))
    evidence=[];pulse_offset=None
    for mode,y,pixels,expanded in samples:
        attempts=[];failed=[];match=None
        for offset in ([pulse_offset] if pulse_offset is not None else range(-2,3)):
            beam=beam_at(api,first+y+offset)
            actual=bytes(beam["pixels"][:beam["valid_cycles"]])
            start=actual.find(expanded);attempts.append((offset,start))
            if start>=0:
                pulse_offset=offset
                match=dict(mode=mode,y=y,pulse_offset=offset,first_pixel_cycle=start,pixels=len(pixels),raster_cycles=len(expanded))
                (work/f"beam-mode{mode}-y{y}.json").write_text(json.dumps(beam,indent=2)+"\n")
                break
            failed.append((offset,beam))
        if not match:
            for offset,beam in failed:
                (work/f"mismatch-mode{mode}-y{y}-offset{offset}.json").write_text(json.dumps(beam,indent=2)+"\n")
        assert match,f"PORTC differs from SPI source at mode {mode}, y={y}: {attempts}"
        evidence.append(match)
    return evidence


def apply_mailbox(api,names,command,success=True,frames=2):
    api.write("SRAM",names["browser_test_input"],bytes(command))
    api.write("SRAM",names["browser_test_length"],bytes((len(command),)))
    api.write("SRAM",names["browser_test_pending"],b"\x01")
    for _ in range(10):
        api.run(frames)
        if api.read("SRAM",names["browser_test_pending"],1)==b"\x00":break
    else:raise AssertionError("AVR did not consume test command")
    assert api.read("SRAM",names["browser_test_result"],1)==bytes((1 if success else 2,)),command


def check_mailbox(api,names):
    """Execute commands through the actual AVR command dispatcher and SPI code."""
    required=("browser_test_input","browser_test_length","browser_test_pending","browser_test_result")
    assert all(name in names for name in required),"build with make test-rom for the diagnostic command mailbox"
    def apply(command,success=True):
        apply_mailbox(api,names,command,success)
    base=27*8*48
    original=b"\xaa"*(8*48)
    api.write("SPIRAM",base,original)
    apply([3,27,1,1,1,32])
    expected=bytearray(original)
    for y in range(8):
        for bit in range(6,12):expected[y*48+bit//8]|=128>>(bit%8)
    assert api.read("SPIRAM",base,384)==expected,"unaligned cell damaged neighboring pixels"
    apply([3,27,63,0,1,32])
    for y in range(8):expected[y*48+47]&=0xc0
    assert api.read("SPIRAM",base,384)==expected,"last text cell damaged neighboring pixels"
    image_addr=0x4000+223*72+71
    apply([4,223,71,1,0xa5]);assert api.read("SPIRAM",image_addr,1)==b"\xa5"
    apply([4,223,72,1,0x5a],False)
    assert api.read("SPIRAM",image_addr,1)==b"\xa5","invalid image command changed SPI memory"
    apply([2,27,5]);descriptor=api.read("SRAM",names["browser_rows"]+27*5,5)
    assert descriptor[0]==5 and int.from_bytes(descriptor[1:3],"little")==0x4000+27*576
    apply([2,27,7]);assert api.read("SPIRAM",base,384)==expected,"row switching lost text canvas"
    return dict(unaligned_cell=True,last_cell=True,image_edge=True,invalid_image_atomic=True,mode_switch_retains_canvas=True)


def server_preview(api,names,work,first):
    """Real server HELLO/POLL output rendered by the actual AVR command path.

    This intentionally injects application commands at the diagnostic mailbox;
    transport/UART claims belong to a separate direct-link integration test.
    """
    sys.path.insert(0,str(ROOT/"server"))
    from server import Service
    from backends import StaticBackend
    import protocol as wire
    service=Service(factory=StaticBackend)
    sequence=1;count=0
    try:
        hello=service.handle(1,wire.header(wire.HELLO,sequence,0,bytes((2,0,0,0,0,1))))
        assert hello and hello[1]==wire.SESSION
        token=wire.HEADER.unpack_from(hello)[3]
        session=next(iter(service.sessions.values()))
        def drain(event=0):
            nonlocal sequence,count
            idle=0
            for _ in range(2000):
                sequence=(sequence+1)&65535
                request=wire.header(wire.POLL,sequence,token,bytes((event,0,0)))
                event=0
                response=service.handle(1,request)
                assert response is not None and response[1] in (wire.COMMAND,wire.IDLE),response
                if response[1]==wire.COMMAND:
                    apply_mailbox(api,names,response[8:]);count+=1;idle=0
                elif session.future is None:
                    idle+=1
                    if idle==3:return
                else:time.sleep(.01)
            raise AssertionError("server screen did not converge")
        drain();api.run(3)
        home=api.command("SCREENSHOT_CAPTURE PNG")
        api.command("SCREENSHOT "+str(work/"server-home.png"))
        home_commands=count
        drain(wire.TOGGLE_IMAGE);api.run(3)
        assert session.picture,"built-in server picture did not open"
        # Compare every native 3bpp line uploaded by the server, not just the
        # visible sample rows used by the cycle-domain raster comparison.
        desired=session.picture[0]
        for y,data in desired.items():
            assert api.read("SPIRAM",0x4000+y*72,72)==data,("server image upload",y)
        picture=api.command("SCREENSHOT_CAPTURE PNG")
        api.command("SCREENSHOT "+str(work/"server-picture.png"))
        preview_work=work/"server-preview";preview_work.mkdir(exist_ok=True)
        raster=check_raster(api,names,preview_work,first)
        result=dict(path="server application replies -> diagnostic mailbox -> AVR dispatcher -> SPI -> native Mode748 raster",
                    transport="mailbox injection; not a UART integration test",home_commands=home_commands,
                    picture_commands=count-home_commands,home_capture=home,picture_capture=picture,
                    exact_image_lines=len(desired),raster=raster)
        (preview_work/"result.json").write_text(json.dumps(result,indent=2)+"\n")
        return result
    finally:service.close()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--emulator",type=Path,default=Path("/home/datastream/dev/cuzebox-ex/cuzebox"))
    parser.add_argument("--rom",type=Path,default=ROOT/"default/UZEBROWS-test.uze")
    parser.add_argument("--elf",type=Path,default=ROOT/"default/UZEBROWS-test.elf")
    parser.add_argument("--output",type=Path,default=ROOT/"default/proof")
    parser.add_argument("--frames",type=int,default=900)
    parser.add_argument("--boot-only",action="store_true",help="capture a production boot without the diagnostic mailbox checks")
    parser.add_argument("--require-assets",action="store_true",help="require the production ROM to load its appended asset payload")
    parser.add_argument("--server-preview",action="store_true",help="render real built-in server home/picture commands through the AVR diagnostic mailbox")
    args=parser.parse_args();work=args.output.resolve();work.mkdir(parents=True,exist_ok=True)
    names=symbols(args.elf.resolve())
    with tempfile.TemporaryDirectory(prefix="uzebrowser-emu-") as temporary:
        runtime=Path(temporary);config=runtime/"config.cfg"
        config.write_text("ResidentBootloader=1\nSpiRamPagesMode=3\nRenderPath=3\nSerialRoute=0\nBaud=9600\n")
        with socket.socket() as reserve:
            reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
        api=Api(port)
        with (work/"emulator.log").open("w") as log:
            command=[str(args.emulator.resolve()),"--headless","--paused","--unthrottled","--data-dir",str(runtime),"--config",str(config),"--api-port",str(port),str(args.rom.resolve())]
            process=subprocess.Popen(command,cwd=runtime,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER="dummy",SDL_AUDIODRIVER="dummy"))
            try:
                api.connect(process);initial=api.command("GET_STATE")
                api.command(f"RUN_TO {names['__main_word']}");api.wait_paused()
                startup_registers=api.command("READ_REGS")
                assert startup_registers["pc"]==names["__main_word"]
                assert startup_registers["sp"]<=0x0eff,("kernel startup stack overlaps video workspaces",startup_registers["sp"])
                api.command("SCANLINE_PROFILE ENABLE");final=api.run(args.frames)
                assert final["frame"]>initial["frame"],"AVR frame count did not advance"
                ready=api.read("SRAM",names["browser_boot_ready"],1)
                if ready!=b"\x01":
                    failure=dict(state=final,registers=api.command("READ_REGS"),sd=api.command("SD_STATUS"),
                                 display_ready=list(api.read("SRAM",names["browser_ready"],1)),
                                 m74_config=list(api.read("SRAM",names["m74_config"],1)))
                    (work/"boot-failure.json").write_text(json.dumps(failure,indent=2)+"\n")
                assert ready==b"\x01","AVR browser did not finish display initialization; see boot-failure.json"
                asset_loaded=api.read("SRAM",names["browser_asset_loaded"],1)[0]
                initial_palette=api.read("SRAM",0x1000,8)
                assert initial_palette==bytes((0,255,7,56,192,63,248,199)),("initial palette corrupted; check kernel UZEBOX_STACK_TOP override",list(initial_palette))
                api.command("SCREENSHOT_SETTINGS PRESET CYCLE");api.command("SCREENSHOT_SETTINGS SET BYPASS_FILTERS 1")
                shot=api.command("SCREENSHOT_CAPTURE PNG")
                assert shot["capture"]["source_valid"],"no completed AVR video field"
                timing=api.command("SCANLINE_PROFILE ROWS 0 271")
                (work/"scanlines.json").write_text(json.dumps(timing,indent=2)+"\n")
                first=shot["capture"]["source_row_first"]
                raster=check_raster(api,names,work,first);checked=[]
                for sample in raster:
                    row=first+sample["y"]+sample["pulse_offset"]
                    stat=next(s for s in timing["rows"] if s["row"]==row)
                    assert stat["valid"] and stat["line_cycles"]==1820,stat
                    checked.append(stat)
                # Raster probes pause inside fields. Complete two fields before
                # exporting the final stable view, before any mailbox mutations.
                final=api.run(3)
                shot=api.command("SCREENSHOT_CAPTURE PNG")
                screenshot_path=work/("production-cycles.png" if args.boot_only else "screen-cycles.png")
                api.command("SCREENSHOT "+str(screenshot_path))
                mailbox={} if args.boot_only else check_mailbox(api,names)
                preview=server_preview(api,names,work,first) if args.server_preview else None
                report=dict(emulator=str(args.emulator.resolve()),rom=str(args.rom.resolve()),initial=initial,startup_registers=startup_registers,final=final,asset_loaded=asset_loaded,initial_palette=list(initial_palette),screenshot_path=str(screenshot_path),screenshot=shot,raster=raster,checked_scanlines=checked,mailbox=mailbox,server_preview=preview,rom_info=api.command("GET_ROM_INFO"),serial=api.command("SERIAL_STATUS"))
                (work/"result.json").write_text(json.dumps(report,indent=2)+"\n")
                if args.require_assets:assert asset_loaded==1,"production ROM did not load its appended SD asset payload"
                print("PASS: AVR boot, native cycle PNG, both Mode748 bands match SPI source; sampled scanlines exactly 1820 clocks")
                print("Evidence:",work)
            finally:
                try:
                    if api.sock:api.command("QUIT")
                except (OSError,RuntimeError,ValueError):pass
                api.close()
                try:process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    process.terminate()
                    try:process.wait(timeout=3)
                    except subprocess.TimeoutExpired:process.kill();process.wait()


if __name__=="__main__":main()
