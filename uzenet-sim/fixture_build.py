"""Build isolated Radio fixtures with the production source and library list."""
from pathlib import Path
import shlex
import subprocess


def room_environment(environment: dict, directory: Path, roms: Path) -> dict:
    return {
        **environment,
        "UZENET_ROM_DIR": str(roms),
        "UZENET_BOOT_ROOT": str(directory / "boot"),
        "UZENET_BOOT_REQUEST_HELPER": str(
            Path(__file__).resolve().parents[1] / "uzenet-room/boot/request_install.py"),
    }


def build_radio(directory: Path, room_socket: Path) -> Path:
    radio = directory / "radio"
    defines = ["-D_POSIX_C_SOURCE=200809L", "-DUZENET_RADIO_TEST_MODE=1"]
    for name, path in {
        "ROOM_SOCKET_PATH": room_socket,
        "RADIO_STATUS_PATH": directory / "radio-status.json",
        "FAVORITES_ROOT": directory / "favorites",
        "BUTTONS_ROOT": directory / "buttons",
        "STATE_ROOT": directory / "state",
        "PREFERENCES_ROOT": directory / "prefs",
        "LEGACY_SETTINGS_ROOT": directory / "legacy",
        "TRACKS_ROOT": directory / "tracks",
        "HEALTH_PATH": directory / "health.tsv",
    }.items():
        defines.append(f'-D{name}="{path}"')
    subprocess.run([
        "make", "--no-print-directory", "-C",
        str(Path(__file__).resolve().parents[1] / "uzenet-radio"),
        f"TARGET={radio}", "CPPFLAGS=" + shlex.join(defines),
        "CFLAGS=-std=c11 -O2 -Wall -Wextra -Werror", "all",
    ], check=True)
    return radio
