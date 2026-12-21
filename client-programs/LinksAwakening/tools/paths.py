"""Locations shared by exporters and emulator checks."""
import os
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def output(profile):
    return ROOT/'default' if profile in ('game','ladx') else ROOT/'default'/profile
def program(profile):
    return 'LinksAwakening' if profile in ('game','ladx') else profile
def artifact(profile,suffix):
    return output(profile)/(program(profile)+suffix)


def emulator_command(rom):
    """Launch an isolated local API emulator using the fixture's working directory."""
    override = os.environ.get('CUZEBOX')
    if os.name == 'nt':
        executable = Path(override).resolve() if override else ROOT/'default/cuzebox.exe'
        return [str(executable), str(rom)]
    executable = Path(override).resolve() if override else ROOT/'default/cuzebox'
    return [str(executable), '--headless', '--unthrottled', str(rom)]
