"""Cycle-exact NTSC sync verification for the Samurai Shodown IV tests."""

from collections import Counter

FIELD = (68,) * 6 + (774,) * 6 + (68,) * 6 + (136,) * 253


class SyncTrace:
    def __init__(self, api, *, first_field=False):
        self.api = api
        self.phases = {0} if first_field else set(range(len(FIELD)))
        self.fall_cycle = None
        self.width = None
        self.pulses = Counter()
        self.periods = Counter()
        api.command("LOGIC_TRACE MASK 4")  # PB0 SYNC transitions only
        api.command("LOGIC_TRACE CLEAR")
        api.command("LOGIC_TRACE ENABLE")

    def drain(self):
        status = self.api.command("LOGIC_TRACE STATUS")
        assert status["first_seq"] == 0, ("SYNC trace ring overflow", status)
        for start in range(0, status["count"], 256):
            count = min(256, status["count"] - start)
            events = self.api.command(f"LOGIC_TRACE READ {start} {count}")["events"]
            assert len(events) == count
            for seq, edge in enumerate(events, start):
                assert edge["type"] == "SYNC" and edge["seq"] == seq, edge
                self.check_edge(edge)
        self.api.command("LOGIC_TRACE CLEAR")

    def check_edge(self, edge):
        cycle = edge["abs_cycle"]
        if edge["value"] == 0:
            if self.fall_cycle is not None:
                period = (cycle - self.fall_cycle) & 0xFFFFFFFF
                expected = 1820 if self.width == 136 else 910
                assert self.width is not None and period == expected, (edge, period, expected)
                self.periods[period] += 1
            self.fall_cycle, self.width = cycle, None
            return
        assert edge["value"] == 1 and self.width is None, edge
        if self.fall_cycle is None:
            return  # A mid-field capture may begin with the previous pulse's rising edge.
        self.width = (cycle - self.fall_cycle) & 0xFFFFFFFF
        self.phases = {(phase + 1) % len(FIELD) for phase in self.phases
                       if FIELD[phase] == self.width}
        assert self.phases, (edge, self.width)
        self.pulses[self.width] += 1

    def frames(self, frames, *, chunk_size=10):
        while frames:
            chunk = min(frames, chunk_size)  # 5,420 edges fit the 8,192-entry ring.
            self.api.frames(chunk)
            self.drain()
            frames -= chunk

    def report(self, minimum_fields):
        assert len(self.phases) == 1, "SYNC trace did not resolve the field phase"
        assert set(self.pulses) == {68, 136, 774}
        assert self.periods[1820] >= minimum_fields * 253
        assert self.periods[910] >= minimum_fields * 18
        return dict(horizontal_intervals=self.periods[1820], vertical_intervals=self.periods[910],
                    pulse_width_counts=dict(self.pulses))
