from pathlib import Path
import argparse
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--value',required=True)
a=p.parse_args()
if not a.output.exists() or a.output.read_text()!=a.value:a.output.write_text(a.value)
