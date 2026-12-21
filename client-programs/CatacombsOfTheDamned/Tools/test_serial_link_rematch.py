#!/usr/bin/env python3
"""Build two host copies of SerialLink.c and run the rematch/gameplay suite."""
from pathlib import Path
import subprocess
import tempfile

from test_serial_link_smooth import compile_copy, write_stubs


ROOT = Path(__file__).resolve().parents[1]
HARNESS = ROOT / "Tools" / "serial_link_host_regression.c"


def main() -> None:
    game = (ROOT / "Game.c").read_text()
    serial = (ROOT / "SerialLink.c").read_text()
    assert "SerialLink_Advertise(Game_localNetworkToken);" in game
    assert "Auto-discovery remains active during seed exchange" in serial

    with tempfile.TemporaryDirectory(prefix="catacombs_serial_rematch_") as temp:
        build = Path(temp)
        stubs = build / "stubs"
        write_stubs(stubs)
        obj_a = compile_copy(build, stubs, "A")
        obj_b = compile_copy(build, stubs, "B")
        # Compile the production configuration separately so the chat-free
        # slot layout and packet path stay covered as well.
        compile_copy(build, stubs, "N", with_chat=False)
        subprocess.run([
            "gcc", "-std=gnu99", "-fsyntax-only",
            "-Wno-implicit-function-declaration",
            "-DF_CPU=28636360UL", "-DWITH_ATTRACT_DEMOS=0",
            "-DWITH_LINK_CHAT=1",
            "-DUART_RX_BUFFER_SIZE=64",
            f"-I{stubs}", f"-I{ROOT}", str(ROOT / "Game.c"),
        ], check=True)
        exe = build / "serial_link_host_regression"
        subprocess.run([
            "gcc", "-std=gnu99", "-O2", "-Wall", "-Wextra", "-Werror",
            str(HARNESS), str(obj_a), str(obj_b), "-o", str(exe)
        ], check=True)
        subprocess.run([str(exe)], check=True)

    print("serial rematch source and host regression OK")


if __name__ == "__main__":
    main()
