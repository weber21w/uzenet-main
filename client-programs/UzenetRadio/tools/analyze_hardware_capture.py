#!/usr/bin/env python3
"""Analyze exported digital SYNC/PWM CSV without connecting to hardware.

Rows contain time_s,sync[,pwm]. Repeated states and blank unchanged cells are
accepted. Time must be seconds; export/rename instrument columns explicitly.
"""
import argparse
import csv
import json
import math
import statistics
from pathlib import Path


def analyze(path, profile, clock=28636360.0, sample_rate=None):
    edges = {'sync': [], 'pwm': []}
    previous = dict.fromkeys(edges)
    last_time = None
    with Path(path).open(newline='') as stream:
        reader = csv.DictReader(stream)
        if not reader.fieldnames or not {'time_s', 'sync'} <= set(reader.fieldnames):
            raise ValueError('CSV requires time_s,sync columns; pwm is optional')
        for row in reader:
            t = float(row['time_s'])
            if not math.isfinite(t) or (last_time is not None and t < last_time):
                raise ValueError('Timestamps must be finite and ordered seconds')
            last_time = t
            for name in edges:
                value = (row.get(name) or '').strip()
                if not value:
                    continue
                if value not in ('0', '1'):
                    raise ValueError(f'{name} must be digital 0 or 1')
                state = int(value)
                if previous[name] is not None and state != previous[name]:
                    edges[name].append((t, state))
                previous[name] = state
    # Two sample periods bound timestamp uncertainty across two measured edges.
    tolerance = 2.0/clock + (2.0/sample_rate if sample_rate else 0.0)
    problems = []
    if sample_rate is not None and sample_rate < 20000000:
        problems.append("Acquisition below 20 MS/s cannot qualify this timing test")
    low_start = None
    falls, widths = [], []
    counts = {'normal': 0, 'equalizing': 0, 'vertical': 0}
    for t, state in edges['sync']:
        if not state:
            low_start = t
            falls.append(t)
        elif low_start is not None:
            width = t-low_start
            widths.append(width)
            match = min(((136, 'normal'), (68, 'equalizing'), (774, 'vertical')),
                        key=lambda item: abs(width-item[0]/clock))
            if abs(width-match[0]/clock) > tolerance:
                problems.append(f'Unexpected SYNC low width {width*1e6:.6f} us')
            else:
                counts[match[1]] += 1
            low_start = None
    periods = [b-a for a, b in zip(falls, falls[1:])]
    for interval in periods:
        if min(abs(interval-cycles/clock) for cycles in (910, 1820)) > tolerance:
            problems.append(f'Unexpected SYNC falling-edge period {interval*1e6:.6f} us')
    if counts['normal'] < 10:
        problems.append('Insufficient normal SYNC pulses (need at least 10)')
    if not counts['equalizing'] or not counts['vertical']:
        problems.append('Capture must include vertical sync; acquire at least 20 ms')
    pwm_report = None
    if edges['pwm'] and profile != 'sync':
        start = None
        high_time = None
        pulses = []
        for t, state in edges['pwm']:
            if state:
                if start is not None and high_time is not None:
                    pulses.append((start, t-start, high_time))
                start, high_time = t, None
            elif start is not None:
                high_time = t-start
        if len(pulses) < 20:
            problems.append('Insufficient complete PWM periods (need at least 20)')
        carrier = 256.0/clock
        values = [128] if profile == 'silence' else [64, 192]
        classified = []
        for t, period, high in pulses:
            if abs(period-carrier) > tolerance:
                problems.append(f'Unexpected PWM carrier period {period*1e6:.6f} us')
            value = min(values, key=lambda v: abs(high/period-v/256.0))
            # Fast-PWM compare action and timestamp quantization affect a
            # pulse by roughly a timer tick; classify with an explicit budget.
            if abs(high-value/256.0*period) > tolerance:
                problems.append(f'Unexpected PWM duty {high/period:.6f}')
            classified.append((t, value))
        changes = []
        for a, b in zip(classified, classified[1:]):
            if a[1] != b[1]:
                changes.append(b[0])
        change_gaps = [b-a for a, b in zip(changes, changes[1:])]
        expected = (1820 if profile == 'low' else 910)/clock
        if profile != 'silence':
            if len(change_gaps) < 10:
                problems.append('Insufficient alternating PCM markers')
            # OCR2A is double buffered: duty changes appear at PWM BOTTOM,
            # so visible marker spacing is quantized to the carrier period.
            for interval in change_gaps:
                if abs(interval-expected) > carrier+tolerance:
                    problems.append(f'Unexpected PCM marker interval {interval*1e6:.6f} us')
        pwm_report = dict(periods=len(pulses), changes=len(changes),
                          carrier_hz=1/statistics.median([p[1] for p in pulses]) if pulses else None,
                          median_marker_us=statistics.median(change_gaps)*1e6 if change_gaps else None,
                          measures='PWM-observed duty changes, not exact OCR2A write timestamps')
    elif profile != 'sync':
        problems.append('No PWM edges; raw PD7/OC2A capture is required for the selected profile')
    return dict(passed=not problems, profile=profile, clock_hz=clock,
                timestamp_tolerance_us=tolerance*1e6, sync_pulses=counts,
                pwm=pwm_report, problems=problems[:50], problem_count=len(problems))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('csv', type=Path)
    parser.add_argument('--profile', choices=('sync', 'silence', 'low', 'high'), required=True)
    parser.add_argument('--clock-hz', type=float, default=28636360)
    parser.add_argument('--sample-rate', type=float, required=True, help='Analyzer acquisition rate in samples/s')
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    if not math.isfinite(args.sample_rate) or not math.isfinite(args.clock_hz) or args.sample_rate <= 0 or args.clock_hz <= 0:
        parser.error('Clock and acquisition rate must be positive')
    try:
        result = analyze(args.csv, args.profile, args.clock_hz, args.sample_rate)
    except (ValueError, KeyError) as error:
        parser.error(str(error))
    encoded = json.dumps(result, indent=2)+'\n'
    if args.output:
        args.output.write_text(encoded)
    print(encoded, end='')
    raise SystemExit(0 if result['passed'] else 1)


if __name__ == '__main__':
    main()
