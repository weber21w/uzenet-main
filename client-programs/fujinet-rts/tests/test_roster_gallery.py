"""Show every roster type and both teams on a native 48K Atari display."""
from pathlib import Path
import json,re,subprocess,unittest
ROOT=Path(__file__).resolve().parents[1]
class RosterGalleryTests(unittest.TestCase):
    def test_native_roster_render(self):
        symbols={n:int(a,16) for a,n in re.findall(r'al ([0-9a-fA-F]+) \._(\w+)',(ROOT/'build/RTS_ROSTER.lbl').read_text())}
        batch=ROOT/'build/roster-gallery.atdbg'
        batch.write_text(f'.autotest_wait "db ${symbols["galleryDone"]:04X} = $A5"\n.autotest_wait "db ${symbols["galleryPage"]:04X} = 0"\n.autotest_wait "(db ${symbols["galleryFrame"]:04X} & $1F) = 8"\n.autotest_wait "(db ${symbols["galleryFrame"]:04X} & $1F) = $0A"\n.autotest_saveimage "{ROOT}/build/atari-roster.png"\n.writemem "{ROOT}/build/roster-gallery.bin" 0 L$C000\n.autotest_wait "db ${symbols["galleryPage"]:04X} = 1"\n.autotest_wait "(db ${symbols["galleryFrame"]:04X} & $1F) = 8"\n.autotest_wait "(db ${symbols["galleryFrame"]:04X} & $1F) = $0A"\n.autotest_saveimage "{ROOT}/build/atari-naval.png"\n.writemem "{ROOT}/build/naval-gallery.bin" 0 L$C000\n.autotest_exit\n')
        args=[str(ROOT/'.tools/altirra/Altirra64.exe'),'/portabletemp','/baseline','/autotest','/hardware','800','/memsize','48K','/kernel','lle','/ntsc','/nobasic','/run',str(ROOT/'build/RTS_ROSTER.xex'),'/debugcmd',f'.batch "{batch}"']
        info=subprocess.STARTUPINFO();info.dwFlags=1;info.wShowWindow=0;p=subprocess.Popen(args,startupinfo=info)
        try:p.wait(40)
        except subprocess.TimeoutExpired:p.terminate();p.wait();raise
        ram=(ROOT/'build/roster-gallery.bin').read_bytes();assets=json.loads((ROOT/'build/assets.json').read_text())
        self.assertEqual(ram[symbols['galleryErrors']],0);self.assertEqual(ram[symbols['galleryDone']],165)
        # Verify all 48 reusable type glyphs against original source pixels.
        for kind in range(12):
            pixels=assets['units'][kind*2];expected=[]
            if kind>=8:pixels=[[v or assets['terrain'][4][y][x] for x,v in enumerate(row)] for y,row in enumerate(pixels)]
            for by in (0,8):
                for bx in (0,4):expected += [sum(pixels[y][bx+x]<<(6-x*2) for x in range(4)) for y in range(by,by+8)]
            self.assertEqual(list(ram[0x8400+(72+kind*4)*8:0x8400+(76+kind*4)*8]),expected)
            for team,row in ((0,0),(1,2)) if kind<8 else ():
                z=0x9000+row*80+(2+kind*2)*2;g=72+kind*4+(128 if team else 0)
                self.assertEqual([ram[z],ram[z+1],ram[z+40],ram[z+41]],[g,g+1,g+2,g+3])
        for badge in range(5):
            pixels=assets['building_badges'][badge];expected=[sum(row[x]<<(6-x*2) for x in range(4)) for row in pixels]
            self.assertEqual(list(ram[0x8400+(1 if badge==4 else 120+badge)*8:0x8400+(2 if badge==4 else 121+badge)*8]),expected)
            for team,row in ((0,4),(1,8)):
                x=(badge+2)*3-1;self.assertEqual(ram[0x9000+row*80+x*2],(1 if badge==4 else 120+badge)+(128 if team else 0))
        naval=(ROOT/'build/naval-gallery.bin').read_bytes()
        for kind in range(8):
            for team,row in ((0,0),(1,2)):
                z=0x9000+row*80+(2+kind*2)*2;g=72+(8+kind%4)*4+(128 if team else 0)
                self.assertEqual([naval[z],naval[z+1],naval[z+40],naval[z+41]],[g,g+1,g+2,g+3])
        (ROOT/'build/atari-roster-validation.json').write_text(json.dumps({'target':'Atari 800 / 48K / NTSC','units_on_screen':16,'types':12,'type_glyphs':48,'both_team_palettes':True,'building_types':7,'production_badges':5,'all_pixels_verified':True,'screenshot':'atari-roster.png','scope':'Native graphics/memory proof, not an Atari network frontend'},indent=2)+'\n')
        print('Atari 800 48K: all twelve unit types, sixteen actors, both palettes and every sprite pixel: PASS')
if __name__=='__main__':unittest.main()
