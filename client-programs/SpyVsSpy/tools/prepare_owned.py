#!/usr/bin/env python3
from pathlib import Path
from rom import ROOT,write_if_changed
source=(ROOT/'data/stream-raster.ld').read_text()
write_if_changed(ROOT/'data/owned-raster.ld',source.replace('.bss 0x800d00','.bss 0x800d01'))
