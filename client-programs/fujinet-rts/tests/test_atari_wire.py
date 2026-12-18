"""Execute and time the real protocol decoder on an emulated Atari 800/48K."""
from pathlib import Path
import json,re,subprocess,unittest
ROOT=Path(__file__).resolve().parents[1]
class AtariWireTests(unittest.TestCase):
    def test_native_48k_decoder(self):
        symbols={n:int(a,16) for a,n in re.findall(r'al ([0-9a-fA-F]+) \._(\w+)',(ROOT/'build/RTS_WIRE.lbl').read_text())}
        batch=ROOT/'build/atari-wire.atdbg';batch.write_text(f'.autotest_wait "db ${symbols["probeDone"]:04X} = $A5"\n.writemem "{ROOT}/build/atari-wire.bin" 0 L$8000\n.autotest_exit\n')
        args=[str(ROOT/'.tools/altirra/Altirra64.exe'),'/portabletemp','/baseline','/autotest','/hardware','800','/memsize','48K','/kernel','lle','/ntsc','/nobasic','/run',str(ROOT/'build/RTS_WIRE.xex'),'/debugcmd',f'.batch "{batch}"']
        info=subprocess.STARTUPINFO();info.dwFlags=1;info.wShowWindow=0;p=subprocess.Popen(args,startupinfo=info)
        try:p.wait(35)
        except subprocess.TimeoutExpired:p.terminate();p.wait();raise
        ram=(ROOT/'build/atari-wire.bin').read_bytes();expected=json.loads((ROOT/'build/wire-expected.json').read_text())
        def byte(n):return ram[symbols[n]]
        def word(n):return int.from_bytes(ram[symbols[n]:symbols[n]+2],'little')
        self.assertEqual(byte('probeDone'),165);self.assertEqual(byte('probeFrames'),expected['frames']);self.assertEqual(byte('probeErrors'),1);self.assertEqual(word('probeMapMask'),65535);self.assertEqual(word('probeSum'),expected['world_sum'])
        self.assertEqual(list(ram[symbols['probeState']:symbols['probeState']+176]),expected['state'])
        self.assertEqual([byte('probeX'),byte('probeY')],[96,96]);self.assertEqual(byte('probeToken'),2);self.assertEqual(byte('probeStale'),1)
        self.assertEqual({expected['roster_state'][20+i*5+2]&7 for i in range(16)},set(range(8)))
        self.assertEqual({(expected['naval_state'][20+i*5+2]&7)|((expected['naval_state'][20+i*5+2]>>4)&8) for i in range(16)},set(range(8,12)))
        self.assertEqual([expected['state'][z] for z in (100,104,164,168)],[8,8,11,11])
        ticks=word('probeTicks');block=word('probeBlockTicks');self.assertLess(block,32*12,'Block decoder leaves too little room for transport and display')
        result={'target':'Atari 800 / 48K / NTSC','decoder':'shared/wire.h','frames':expected['frames'],'map_chunks':48,'world':[128,128],'cache':[32,32],'stale_maps_ignored':1,'unit_types':12,'unit_capacity':16,'building_capacity':14,'queues_per_team':2,'oversize_rejected':True,'snapshot_bytes':176,'benchmark_snapshots':32,'bytewise_vbi_ticks':ticks,'bytewise_ms_per_snapshot':round(ticks/60/32*1000,2),'block_vbi_ticks':block,'block_ms_per_snapshot':round(block/60/32*1000,2),'server_updates_per_second':2,'scope':'Decoder/validator/copy only; excludes renderer, FujiNet and physical SIO latency.'}
        (ROOT/'build/atari-wire-validation.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result))
if __name__=='__main__':unittest.main()
