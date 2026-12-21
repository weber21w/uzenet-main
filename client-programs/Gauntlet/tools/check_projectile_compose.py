"""Run the native AVR compose reference fixture through CUzeBox."""
import json
from check_projectile_cull_units import run_suite,ROOT

if __name__=="__main__":
    report=run_suite("compose")
    out=ROOT/"build/projectile-compose";out.mkdir(parents=True,exist_ok=True)
    (out/"test.json").write_text(json.dumps(report,indent=2)+"\n")
