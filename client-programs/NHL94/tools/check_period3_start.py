#!/usr/bin/env python3
"""Replay 1,181 original third-period startup updates with recorded clocks."""
import sys
from check_period2_timing import ROOT, main

if __name__ == '__main__':
    sys.argv[1:1] = [
        '--fixture', str(ROOT/'tests/fixtures/period3-start-timing.zlib'),
        '--provenance', str(ROOT/'tests/fixtures/period3-start-timing-reference.json'),
    ]
    main()
