#!/usr/bin/env python3
from pathlib import Path
import subprocess
import tempfile

from uzenet_preferences import PreferenceStore


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-preferences-py-") as name:
        root = Path(name)
        store = PreferenceStore(root)
        store.update(123, {
            "radio.volume_percent": "90",
            "lichess.board_theme": "classic",
        })
        assert store.get(123, "radio.volume_percent") == "90"
        assert store.namespace(123, "radio") == {"radio.volume_percent": "90"}

        cli = Path(__file__).resolve().parents[1] / "uzenet-pref"
        subprocess.run([str(cli), "--root", str(root), "set", "123",
                        "radio.quality_policy", "reliable"], check=True)
        assert store.get(123, "radio.quality_policy") == "reliable"

        store.set(123, "lichess.sound", "on")
        result = subprocess.run([str(cli), "--root", str(root), "get", "123",
                                 "lichess.sound"], check=True, text=True,
                                capture_output=True)
        assert result.stdout.strip() == "on"
        store.delete(123, "radio.volume_percent")
        assert store.get(123, "radio.volume_percent") is None
    print("PASS: Python/C centralized preference compatibility")


if __name__ == "__main__":
    main()
