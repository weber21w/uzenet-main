#!/usr/bin/env python3
"""Upper-bound repeat-only reception against native field packet deadlines.

Assume an unlimited queue, zero parsing/handoff overhead, and rows0/1 already
loaded. Only the implemented two slots per repeated cell count as reception.
Failure here proves that additional receive slots or a different schedule are
needed; success alone does not qualify buffering, streaming or a deadline.
"""
from hashlib import sha256
import json
from repeat_frame_format import rows
from rom import ROOT,write_if_changed


def h(p):return sha256(p.read_bytes()).hexdigest()


def main():
    archives=sorted((ROOT/'data/tests/sparse-repeat-frame/fields').glob('*.bin'));assert len(archives)==23
    paths=('tools/analyze_repeat_rx_capacity.py','tools/repeat_frame_format.py','tools/repeat_format.py',
           'tools/sparse_format.py','tools/generate_repeat_rx_scanline.py',*(str(p.relative_to(ROOT)) for p in archives))
    hashes={p:h(ROOT/p) for p in paths};results=[]
    for path in archives:
        packets=[packet for packet,pal in rows(path.read_bytes(),2)]
        lengths=[len(packet)+1 for packet in packets]
        slots=[2*int.from_bytes(p[8:12],'little').bit_count() if p[:4]==b'\xff'*4 else 0 for p in packets]
        first=None;received=slots[0];required=0;worst=0
        for y in range(2,240):
            received+=slots[y-1];required+=lengths[y]
            deficit=required-received;worst=max(worst,deficit)
            if deficit>0 and first is None:first=y
        results.append(dict(name=path.stem,source=str(path.relative_to(ROOT)),receive_slots_before_final_row=received,
                            stream_bytes_after_preload=required,first_missed_optimistic_deadline=first,
                            maximum_cumulative_deficit_bytes=worst,additional_total_bytes_needed=max(0,required-received)))
    assert hashes=={p:h(ROOT/p) for p in paths}
    report=dict(passed=True,scope=__doc__,sources=hashes,preloaded_rows=2,slots_per_repeated_cell=2,unlimited_queue_assumed=True,
                zero_parser_handoff_overhead_assumed=True,results=results,
                fields_failing_optimistic_deadline=sum(r['first_missed_optimistic_deadline'] is not None for r in results),
                full_field_streaming_qualified=False)
    write_if_changed(ROOT/'data/tests/repeat-rx-capacity.json',json.dumps(report,indent=2)+'\n')
    print(f"Repeat-only upper bound misses deadlines in {report['fields_failing_optimistic_deadline']}/23 fields; additional slots are required")


if __name__=='__main__':main()
