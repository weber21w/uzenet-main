"""Launch two visible CUzeBox consoles connected through a local UART cable."""
from pathlib import Path
import shutil,socket,subprocess
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'default'
def main():
    symbols={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    if symbols.get('gauntlet_link_cable')!=1:
        raise SystemExit('Link cable support is disabled. Normal builds use UZENET. Rebuild with UZENET=0 LINK_CABLE=1 to enable the legacy cable transport.')
    with socket.socket() as sock:
        sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    for index in range(2):
        directory=ROOT/f'build/play-link-{index+1}';directory.mkdir(parents=True,exist_ok=True)
        for pattern in ('GAUNT128.UZE','LVL*.DAT','MUS*.DAT','DEMO.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','FRNT*.DAT','PAUSE.DAT','ROUTES.DAT'):
            for source in OUT.glob(pattern):shutil.copy2(source,directory/source.name)
        if not (directory/'GAUNT128.UZE').exists():raise SystemExit('Build Gauntlet first.')
        settings={'ApiServer':0,'DisplayGameOnly':1,'RenderPath':3,'FrameMerge':0,
                  'FrameRateLimiter':1,'SpiRamPagesMode':3,'AudioMasterVolume':70 if index==0 else 0,
                  'SerialRoute':5,'TcpSerialMode':1-index,'TcpSerialHost':'127.0.0.1',
                  'TcpSerialPort':port,'TcpSerialAutoReconnect':1}
        (directory/'config.cfg').write_text(''.join(f'{key}="{value}"\n' for key,value in settings.items()))
        subprocess.Popen([str(OUT/'cuzebox.exe'),'--config',str(directory/'config.cfg'),str(directory/'GAUNT128.UZE')],cwd=directory)
    print('Two consoles launched. Start a game on either console; the other joins from its title screen. Each uses controller 1 and follows its own elf. Both displays go black while state synchronizes.')
if __name__=='__main__':main()
