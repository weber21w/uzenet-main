"""Compatibility entry point; implementation lives under fujinet/integration."""
from pathlib import Path
import runpy
runpy.run_path(str(Path(__file__).resolve().parents[2]/'fujinet/integration/local_test.py'), run_name='__main__')
