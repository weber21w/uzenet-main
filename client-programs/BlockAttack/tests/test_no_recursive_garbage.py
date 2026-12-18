#!/usr/bin/env python3
from pathlib import Path

source = (Path(__file__).resolve().parents[1] / "ba_game.c").read_text()

# Only BA_ClearBlocks should call the iterative clearer; it must not call itself.
assert source.count("BA_GarbageClearer(g,") == 1
assert "BA_GarbageMarker(g," not in source
assert "BA_ExpandGarbageMarksById(g, id_bits);" in source
assert "BA_GarbageRowMaskForId" in source
print("garbage traversal recursion contract: ok")
