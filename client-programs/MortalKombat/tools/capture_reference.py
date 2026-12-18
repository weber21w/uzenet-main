"""Headless, deterministic Genesis Plus GX captures of the supplied ROM.

The emulator is a host-side extraction dependency, never Uzebox firmware.
"""
import argparse
import os
import ctypes as C
import hashlib
import json
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
EXPECTED = '666f6c9e28cc04e5903bdc6b3f4872a3ffe62029edd7f713c3ab56cf245fb3f5'

class Game(C.Structure):
    _fields_ = [('path', C.c_char_p), ('data', C.c_void_p), ('size', C.c_size_t), ('meta', C.c_char_p)]

def capture(end=3600, every=120, start=0, inputs=None, output='reference', vdp=False, audio=False, patches=None, six_button=False, resume=None, resume_frame=0, experiment=None, rom_patches=None):
    rom = next((ROOT / 'assets').glob('*.md'))
    data = rom.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    if digest != EXPECTED:
        raise ValueError('ROM hash differs from the enhanced v2.6 reference')
    # Optional extraction-only instrumentation; never modifies the supplied ROM.
    # Record every checked patch and the resulting loaded hash in provenance.
    if rom_patches:
        modified=bytearray(data)
        for patch in rom_patches:
            a=patch['offset'];old=bytes.fromhex(patch['expected']);new=bytes.fromhex(patch['replacement'])
            assert len(old)==len(new) and bytes(modified[a:a+len(old)])==old
            modified[a:a+len(new)]=new
        data=bytes(modified)
    loaded_digest=hashlib.sha256(data).hexdigest()
    out = ROOT / 'build' / output
    out.mkdir(parents=True, exist_ok=True)
    loaded_rom=rom
    if rom_patches:
        # This core requests full paths and does not consume Game.data.
        loaded_rom=out/'instrumented.md';loaded_rom.write_bytes(data)
    corepath = Path(os.environ.get('MK_REFERENCE_CORE', str(ROOT / 'tools/vendor' / ('genesis_plus_gx_libretro.dll' if os.name=='nt' else 'genesis_plus_gx_libretro.so'))))
    core = C.CDLL(str(corepath))
    pixel_format = 0
    current = None
    frame = 0
    events = inputs or []
    callbacks = []
    samples=[];audio_frames=[]
    six_device=513
    def callback(name, result, args, function):
        cb = C.CFUNCTYPE(result, *args)(function)
        callbacks.append(cb)
        getattr(core, name)(cb)
    def environment(cmd, ptr):
        nonlocal pixel_format,six_device
        if cmd==35:
            class Description(C.Structure):_fields_=[('desc',C.c_char_p),('id',C.c_uint)]
            class Info(C.Structure):_fields_=[('types',C.POINTER(Description)),('count',C.c_uint)]
            info=C.cast(ptr,C.POINTER(Info))[0]
            for i in range(info.count):
                label=info.types[i].desc.decode()
                if '6' in label and 'pad' in label.lower() and 'team' not in label.lower() and 'way' not in label.lower():six_device=info.types[i].id
            return True
        if cmd == 10:
            pixel_format = C.cast(ptr, C.POINTER(C.c_int))[0]
            return pixel_format in (0, 1, 2)
        if cmd == 3:
            C.cast(ptr, C.POINTER(C.c_bool))[0] = False
            return True
        if cmd == 17:
            C.cast(ptr, C.POINTER(C.c_bool))[0] = False
            return True
        if cmd == 16:
            return True
        return False
    def video(ptr, width, height, pitch):
        nonlocal current
        if not ptr or frame < start or frame % every:
            return
        raw = C.string_at(ptr, height * pitch)
        if pixel_format == 1:
            a = np.frombuffer(raw, np.uint8).reshape(height, pitch)[:, :width*4].reshape(height,width,4)
            rgb = a[:, :, [2,1,0]].copy()
        else:
            a = np.frombuffer(raw, '<u2').reshape(height,pitch//2)[:, :width].astype(np.uint32)
            if pixel_format == 2:
                rgb = np.stack((((a>>11)&31)*255//31, ((a>>5)&63)*255//63, (a&31)*255//31), axis=-1)
            else:
                rgb = np.stack((((a>>10)&31)*255//31, ((a>>5)&31)*255//31, (a&31)*255//31), axis=-1)
        current = Image.fromarray(rgb.astype(np.uint8))
    callback('retro_set_environment', C.c_bool, [C.c_uint,C.c_void_p], environment)
    callback('retro_set_video_refresh', None, [C.c_void_p,C.c_uint,C.c_uint,C.c_size_t], video)
    def audio_batch(p,n):
        if audio and frame>=start:
            samples.append(C.string_at(p,n*4));audio_frames.append((frame,n))
        return n
    callback('retro_set_audio_sample', None, [C.c_int16,C.c_int16], lambda l,r: samples.append(np.array([l,r],dtype='<i2').tobytes()) if audio and frame>=start else None)
    callback('retro_set_audio_sample_batch', C.c_size_t, [C.c_void_p,C.c_size_t], audio_batch)
    callback('retro_set_input_poll', None, [], lambda: None)
    def input_state(port,device,index,key):
        return int(any(e['start'] <= frame < e['end'] and e.get('port',0)==port and key in e['buttons'] for e in events))
    callback('retro_set_input_state', C.c_int16, [C.c_uint]*4,input_state)
    core.retro_init()
    core.retro_load_game.argtypes = [C.POINTER(Game)]
    core.retro_load_game.restype = C.c_bool
    buf = C.create_string_buffer(data)
    game = Game(str(loaded_rom).encode(), C.cast(buf,C.c_void_p), len(data), None)
    if not core.retro_load_game(C.byref(game)):
        raise RuntimeError('Genesis Plus GX could not load the ROM')
    if six_button:
        core.retro_set_controller_port_device.argtypes=[C.c_uint,C.c_uint]
        for port in (0,1):core.retro_set_controller_port_device(port,six_device)
    class Geometry(C.Structure):
        _fields_=[('w',C.c_uint),('h',C.c_uint),('mw',C.c_uint),('mh',C.c_uint),('aspect',C.c_float)]
    class Timing(C.Structure):
        _fields_=[('fps',C.c_double),('sample_rate',C.c_double)]
    class AV(C.Structure):
        _fields_=[('geometry',Geometry),('timing',Timing)]
    av=AV();core.retro_get_system_av_info(C.byref(av))
    core.retro_serialize_size.restype = C.c_size_t
    core.retro_serialize.argtypes = [C.c_void_p, C.c_size_t]
    core.retro_serialize.restype = C.c_bool
    core.retro_unserialize.argtypes = [C.c_void_p,C.c_size_t]
    core.retro_unserialize.restype = C.c_bool
    records = []
    if resume:
        saved=Path(resume).read_bytes();state=C.create_string_buffer(saved,len(saved))
        assert core.retro_unserialize(state,len(saved))
    try:
        if experiment:
            def advance(buttons,opponent_buttons=None):
                nonlocal frame,events
                events=[dict(start=frame,end=frame+1,buttons=buttons)]
                if opponent_buttons is not None:events.append(dict(start=frame,end=frame+1,buttons=opponent_buttons,port=1))
                core.retro_run();frame+=1
                return current
            experiment(core,advance,saved,six_device)
        for frame in range(resume_frame if resume else 0,end):
            for patch in patches or []:
                if patch['frame']!=frame:continue
                state=C.create_string_buffer(core.retro_serialize_size())
                assert core.retro_serialize(state,len(state))
                assert state.raw[:16]==b'GENPLUS-GX 1.7.6'
                offset=patch['wram_offset'];assert 0<=offset<65535
                data=bytearray(state.raw);data[16+offset:18+offset]=int(patch['value']).to_bytes(2,'little')
                updated=C.create_string_buffer(bytes(data),len(data))
                assert core.retro_unserialize(updated,len(updated))
            core.retro_run()
            if frame >= start and frame % every == 0 and current is not None:
                name = f'{frame:06d}.png'
                current.save(out/name)
                if vdp:
                    state = C.create_string_buffer(core.retro_serialize_size())
                    if not core.retro_serialize(state,len(state)):
                        raise RuntimeError('Could not capture VDP state')
                    if state.raw[:16]!=b'GENPLUS-GX 1.7.6':
                        raise ValueError('Unsupported Genesis Plus GX state layout')
                    # Genesis Plus GX 1.7.6: header, 64K WRAM, 8K ZRAM,
                    # one-byte zstate, four-byte zbank, sixteen IO registers.
                    offset=16+65536+8192+1+4+16
                    (out/f'{frame:06d}.vdp').write_bytes(state.raw[offset:offset+1024+65536+128+128+32])
                    (out/f'{frame:06d}.wram').write_bytes(state.raw[16:16+65536])
                records.append({'frame':frame,'file':name,'size':list(current.size)})
        state = C.create_string_buffer(core.retro_serialize_size())
        if core.retro_serialize(state,len(state)):
            (out/'final.state').write_bytes(state.raw)
    finally:
        core.retro_unload_game()
        core.retro_deinit()
    meta = dict(rom=rom.name,sha256=digest,fps=av.timing.fps,core_sha256=hashlib.sha256(corepath.read_bytes()).hexdigest(),
                source='https://github.com/libretro/Genesis-Plus-GX',end=end,every=every,start=start,inputs=events,patches=patches or [],six_button=six_button,frames=records,resume=str(resume) if resume else None,resume_frame=resume_frame,resume_sha256=hashlib.sha256(saved).hexdigest() if resume else None)
    if rom_patches:meta.update(rom_patches=rom_patches,instrumented_sha256=loaded_digest)
    (out/'capture.json').write_text(json.dumps(meta,indent=2))
    if audio:
        (out/'audio.pcm').write_bytes(b''.join(samples))
        (out/'audio.json').write_text(json.dumps(dict(sample_rate=av.timing.sample_rate,fps=av.timing.fps,frames=audio_frames),indent=2))
    thumbs = records[::max(1,len(records)//48)]
    sheet = Image.new('RGB',(640,132*max(1,(len(thumbs)+3)//4)))
    draw = ImageDraw.Draw(sheet)
    for i,r in enumerate(thumbs):
        x,y = i%4*160,i//4*132
        sheet.paste(Image.open(out/r['file']).resize((160,112)),(x,y))
        draw.text((x+4,y+114),str(r['frame']),fill='white')
    sheet.save(out/'contact.png')
    print(json.dumps({'frames':len(records),'output':str(out)}))

if __name__ == '__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--end',type=int,default=3600)
    p.add_argument('--every',type=int,default=120)
    p.add_argument('--start',type=int,default=0)
    p.add_argument('--inputs',type=Path)
    p.add_argument('--output',default='reference')
    p.add_argument('--vdp',action='store_true')
    p.add_argument('--audio',action='store_true')
    p.add_argument('--six-button',action='store_true')
    p.add_argument('--resume',type=Path)
    p.add_argument('--resume-frame',type=int,default=0)
    p.add_argument('--patches',type=Path,help='Explicit frame/WRAM word patches, recorded in provenance')
    a=p.parse_args()
    if not 0 <= a.start < a.end or a.every < 1:
        p.error('Require 0 <= start < end and every >= 1')
    capture(a.end,a.every,a.start,json.loads(a.inputs.read_text()) if a.inputs else None,a.output,a.vdp,a.audio,json.loads(a.patches.read_text()) if a.patches else None,a.six_button,a.resume,a.resume_frame)
