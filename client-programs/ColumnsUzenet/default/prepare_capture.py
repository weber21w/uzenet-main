from pathlib import Path
r=Path('/mnt/c/uzenet-master/client-programs/ColumnsUzenet')
s=(r/'tools/check_network_avr.py').read_text().replace("R=Path(__file__).resolve().parents[1]",f"R=Path('{r}')").replace("D=R/'default/network-test'","D=R/'default/match-screenshots'")
a=s.index('                if not initialized[i]:');b=s.index('                for owner in range(2):',a)
s=s[:a]+s[b:]
a=s.index('        if field==500:');b=s.index('finally:',a)
s=s[:a]+'''        if field==500:
            from PIL import Image
            for i,a in enumerate(apis):
                a.command('BREAK CLEAR ALL')
                a.command('RESUME');time.sleep(.12);a.command('PAUSE')
                a.screenshot(D/f'player-{i+1}.bmp')
                Image.open(D/f'player-{i+1}.bmp').save(D/f'player-{i+1}.png')
            break
'''+s[b:]
(r/'default/capture_match.py').write_text(s)
