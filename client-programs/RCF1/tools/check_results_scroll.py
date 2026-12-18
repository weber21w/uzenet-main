"""Compile the production results drawer against a bounded SPI/RAM fixture."""
from pathlib import Path
import shutil,subprocess,tempfile
R=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'results-scroll'
    subprocess.run([shutil.which('gcc'),'-O2','-std=c99','-Wall','-Wextra','-Werror',
        '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-DRCPROAM_VM_RAM_TILES=32',
        '-Itools/nes_equiv/shim','-I.','tools/results_scroll_host_test.c','rcp_results.c','-o',str(exe)],cwd=R,check=True)
    subprocess.run([str(exe)],cwd=R,check=True)
