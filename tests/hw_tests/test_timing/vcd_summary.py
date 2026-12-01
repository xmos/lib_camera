# Copyright 2026 XMOS LIMITED.
# This Software is subject to the terms of the XMOS Public Licence: Version 1.

"""Summarise MIPI frame timing from the xscope.vcd produced by test_timing."""

import argparse
from collections import defaultdict
from pathlib import Path
from statistics import mean

UNIT_TO_MS = {"s": 1e3, "ms": 1.0, "us": 1e-3, "ns": 1e-6, "ps": 1e-9}
PROBE_INIT = 0xFFFFFFFF  # probes are initialised to -1


def parse_vcd(path):
    """Return the (time_ms, value) events of each probe."""
    names, events = {}, defaultdict(list)
    tick_ms, t = 1.0, 0
    lines = iter(Path(path).read_text().splitlines())
    for line in lines:
        tokens = line.split()
        if not tokens:
            continue
        if tokens[0] == "$timescale":
            value, unit = next(lines).split()
            tick_ms = float(value) * UNIT_TO_MS[unit]
        elif tokens[0] == "$var":
            names[tokens[3]] = tokens[4]
        elif tokens[0].startswith("#"):
            t = int(tokens[0][1:])
        elif tokens[0].startswith("b"):
            value = int(tokens[0][1:], 2)
            if value != PROBE_INIT:
                events[names[tokens[1]]].append((t * tick_ms, value))
    return events


def times(probe_events):
    return [t for t, _ in probe_events]


def frame_timings(events):
    """Return per-frame (SOF to EOF, EOF to SOF, SOF to SOF, lines, line period) in ms."""
    sof, eof, lines = (times(events[p]) for p in ("SOF", "EOF", "RAW8"))
    frames = []
    for start, next_start in zip(sof, sof[1:]):
        end = min(t for t in eof if t > start)
        rows = [t for t in lines if start < t < end]
        line_period = (rows[-1] - rows[0]) / (len(rows) - 1)
        frames.append((end - start, next_start - end, next_start - start,
                       len(rows), line_period))
    return frames


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vcd", nargs="?", default=Path(__file__).parent / "xscope.vcd")
    events = parse_vcd(parser.parse_args().vcd)
    frames = frame_timings(events)
    assert frames, "No complete frames found"

    actives, blanks, periods, nlines, line_periods = zip(*frames)
    print(f"Frames          : {len(frames)}")
    print(f"SOF to EOF      : {mean(actives):.3f} ms")
    print(f"EOF to SOF      : {mean(blanks):.3f} ms")
    print(f"SOF to SOF      : {mean(periods):.3f} ms "
          f"(min {min(periods):.3f}, max {max(periods):.3f})")
    print(f"Frame rate      : {1e3 / mean(periods):.2f} fps")
    print(f"Lines per frame : {', '.join(map(str, sorted(set(nlines))))}")
    print(f"Line period     : {mean(line_periods) * 1e3:.3f} us")
    print(f"Missing data    : {'yes' if any(v for _, v in events['Missing_Data']) else 'no'}")


if __name__ == "__main__":
    main()
