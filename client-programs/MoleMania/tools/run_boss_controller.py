"""Run the controller-only encounter against a generated native SPI harness."""
from pathlib import Path
import subprocess,sys
root=Path(__file__).resolve().parents[1];out=Path(sys.argv[1])
if not (out/'backend.c').exists():
    from test_spi_backend import main
    main(output=out,generate_only=True)
s=(out/'backend.c').read_text()
(out/'bot.c').write_text(s[:s.index('int main(void){')]+(root/'tools/boss_controller_fixture.c').read_text())
subprocess.run(['gcc','-std=gnu99','-O2','-g','-DMOLE_SPI_VIDEO=1','-I'+str(out),'-I'+str(root),str(out/'bot.c'),str(root/'vs_game.c'),str(root/'vs_view.c'),'-o',str(out/'bot')],check=True)
subprocess.run([str(out/'bot')],cwd=out,check=True)
