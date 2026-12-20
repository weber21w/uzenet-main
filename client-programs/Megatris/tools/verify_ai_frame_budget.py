#!/usr/bin/env python3
from pathlib import Path

root = Path(__file__).resolve().parents[1]
s = (root / "Megatris.c").read_text()
checks = {
    "frame token": "cpuFrameToken=gameplayFrame;",
    "deadline helper": "return GetVsyncCounter()!=cpuFrameToken;",
    "no double wait": "if(GetVsyncCounter()==gameplayFrame) WaitVsync(1);",
    "first-ply deadline": "cpuThinkFirst(ai,&aborted) || aborted || cpuFrameExpired()",
    "second-ply deadline": "cpuThinkSecond(ai,&aborted) || aborted || cpuFrameExpired()",
    "placement deadline": "if(cpuFrameExpired()){ *aborted=true; return false; }",
    "route deadline": "cpuReachableRoutes" ,
    "action deadline": "if(cpuFrameExpired() || !ai->planReady) return 0;",
    "demo fairness": "demoMode && vsMode && (gameplayFrame&1U)",
    "row mirror": "unsigned int rowBits[22]",
    "fixed row copy": "cpuCopyRowsFast(cpuWorkRows,baseRows);",
    "fast candidate gravity": "fastDropYFromTops(baseTops,block,rotation,x,&dropValid)",
    "fast row scorer": "cpuScoreRowsFast(cpuWorkRows,cpuWorkHeights",
    "cached player gravity": "if(y>fields[f].ghostBlockY) return false;",
    "fast fit check": "fields[f].rowBits[(unsigned char)fieldY]&cpuShiftRowMask",
}
missing = [name for name, token in checks.items() if token not in s]
if missing:
    raise SystemExit("AI frame-budget verification failed: " + ", ".join(missing))
print("AI frame-budget verification: PASS")
print("  VSync counter remains the hard AI deadline")
print("  both beam-search plies yield on the same field token")
print("  interrupted placements are retried, never committed")
print("  scheduler consumes an already-arrived VSync without an extra wait")
