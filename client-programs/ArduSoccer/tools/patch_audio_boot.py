#!/usr/bin/env python3
"""Keep the shared SDK unchanged; add the port's quiet PWM startup locally."""
from pathlib import Path
import sys
source=Path(sys.argv[1]).read_text()
needle='\t//Initialize I/O registers'
assert source.count(needle)==1
source=source.replace(needle,'\textern void SoccerAudioBoot(void);\n\tSoccerAudioBoot();\n'+needle)
needle='io_set(OCR2A,0),'
assert source.count(needle)==1
source=source.replace(needle,'io_set(OCR2A,128),')
Path(sys.argv[2]).write_text(source)
