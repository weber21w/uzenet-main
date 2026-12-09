"""Current serial-client validation (v4); predecessor fixtures live in tests/reference/v3."""
import runpy
from pathlib import Path
runpy.run_path(str(Path(__file__).with_name("check_minimal.py")),run_name="__main__")
