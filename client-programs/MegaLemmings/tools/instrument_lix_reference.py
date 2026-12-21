#!/usr/bin/env python3
"""Add optional verifier-only tracing to the pinned CC0 Lix reference.

No physics code is modified. Rebuild afterwards; set MEGALEMMINGS_TRACE to
the JSONL output path when running bin/lix --verify ONE_REPLAY.
"""
import argparse
from pathlib import Path

PIN = 'f1e805048fe439a4a0e9cc650c613713ababac8b'
HOOK = r'''
        import std.stdio : File;
        import std.process : environment;
        import basics.rect : Point;
        import tile.phymap : Phybit;
        import std.conv : to;
        import std.json : JSONValue;
        auto tracePath = environment.get("MEGALEMMINGS_TRACE", "");
        File trace;
        if (tracePath.length) {
            trace = File(tracePath, "w");
            trace.writeln(`{"format":"lix-trace-v1","source_origin":60,"projection":"2x2 OR, fixed 608x200 solid tiles, FNV1a64"}`);
        }
        void traceTick() {
            if (!tracePath.length || now < 59) return;
            auto tr = cs.tribes.theSingleTribe;
            JSONValue row;
            row["tick"] = JSONValue(cast(int)now - 60);
            row["source_tick"] = JSONValue(cast(int)now);
            row["saved"] = JSONValue(tr.score.lixSaved.raw);
            JSONValue[] actors;
            foreach (id, ref l; tr.lixvecImpl) {
                if (!l.healthy) continue;
                JSONValue a;
                a["id"] = JSONValue(cast(int)id);
                a["x"] = JSONValue(cast(int)l.ex);
                a["y"] = JSONValue(cast(int)l.ey);
                a["dir"] = JSONValue(l.facingLeft ? -1 : 1);
                a["state"] = JSONValue(to!string(l.ac));
                a["frame"] = JSONValue(l.constJob.frame);
                actors ~= a;
            }
            row["actors"] = JSONValue(actors);
            ulong hash = 14695981039346656037UL;
            foreach (ty; 0 .. 25) foreach (tx; 0 .. 76) foreach (dy; 0 .. 8) {
                ubyte bits;
                foreach (dx; 0 .. 8) {
                    int x = (tx*8+dx)*2, y = (ty*8+dy)*2;
                    if (x >= cs.lookup.xl || y >= cs.lookup.yl) continue;
                    bool solid;
                    foreach (sy; 0 .. 2) foreach (sx; 0 .. 2)
                        if (x+sx < cs.lookup.xl && y+sy < cs.lookup.yl)
                            solid |= (cs.lookup.get(Point(x+sx,y+sy)) & Phybit.terrain) != 0;
                    if (solid) bits |= cast(ubyte)(0x80 >> dx);
                }
                hash = (hash ^ bits) * 1099511628211UL;
            }
            import std.format : format;
            row["terrain"] = JSONValue(format("%016x",hash));
            trace.writeln(row.toString());
        }
'''

def main():
    import subprocess
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('checkout', type=Path)
    a = p.parse_args()
    actual = subprocess.check_output(['git','rev-parse','HEAD'],cwd=a.checkout,text=True).strip()
    if actual != PIN:
        p.error('reference revision differs: '+actual)
    path = a.checkout/'src/game/nurse/verify.d'
    original = subprocess.check_output(['git','show','HEAD:src/game/nurse/verify.d'],cwd=a.checkout,text=True)
    modified = original.replace('        bool mercyKilled = false;', HOOK+'\n        bool mercyKilled = false;')
    modified = modified.replace('            updateOnce();','            updateOnce();\n            traceTick();')
    if path.read_text() not in (original, modified):
        p.error('verifier has unrelated local changes')
    path.write_text(modified)
    print('Installed verifier trace hook at '+str(path))

if __name__ == '__main__':
    main()
