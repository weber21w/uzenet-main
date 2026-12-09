"""Apply small native-cell hooks to the pinned Lynx 2.9.3 release."""
from pathlib import Path
import argparse,hashlib,shutil

PIN='174b7f2866a60f3247ba75f5c7dbb10b124aede4a1359312de15f3bfebd2050f'

def prepare(root):
    root=Path(root)
    here=Path(__file__).resolve().parent
    p=root/'src/LYCurses.c';s=p.read_text()
    if '#include "unos_cells.inc"' not in s:
        # Curses is still responsible for layout composition. We export cells
        # after its normal refresh, never interpreting the PTY's ANSI output.
        s=s.replace('void LYrefresh(void)\n{','#include "unos_cells.inc"\n\nvoid LYrefresh(void)\n{',1)
        marker='\n}\n\nvoid lynx_force_repaint(void)'
        assert s.count(marker)==1
        s=s.replace(marker,'\n    unos_lynx_present();'+marker,1)
        p.write_text(s)
    p=root/'src/LYStrings.c';s=p.read_text()
    if 'extern void unos_lynx_present(void);' not in s:
        # Form editors sometimes call refresh directly. Force a cell snapshot
        # immediately before their blocking input read as well.
        marker='static int LYgetch_for(int code)\n{'
        assert s.count(marker)==2
        s=s.replace(marker,'extern void unos_lynx_present(void);\n\n'+marker)
        marker='\n    c = GetChar();\n    lynx_nl2crlf(FALSE);'
        assert s.count(marker)==1
        s=s.replace(marker,'\n    if (LYCursesON) { refresh(); unos_lynx_present(); }'+marker,1)
        p.write_text(s)
    shutil.copyfile(here/'unos_cells.inc',root/'src/unos_cells.inc')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('root',type=Path);prepare(p.parse_args().root)
