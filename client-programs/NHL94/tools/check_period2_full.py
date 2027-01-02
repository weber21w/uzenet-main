#!/usr/bin/env python3
"""Replay a complete second period against the original, with recorded clocks."""
import sys
from check_period2_timing import ROOT, main

if __name__ == '__main__':
    sys.argv[1:1] = [
        '--fixture', str(ROOT/'tests/fixtures/period2-full-timing.zlib'),
        '--provenance', str(ROOT/'tests/fixtures/period2-full-timing-reference.json'),
    ]
    main()
