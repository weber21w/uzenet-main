"""Run the native AVR slots reference fixture through CUzeBox."""
import json
from check_projectile_cull_units import run_suite,ROOT

if __name__=="__main__":
    report=run_suite("slots")
    out=ROOT/"build/projectile-slots";out.mkdir(parents=True,exist_ok=True)
    (out/"test.json").write_text(json.dumps(report,indent=2)+"\n")
