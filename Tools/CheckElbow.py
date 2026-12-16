"""Check main-arm flexion on the drawn skin during a CRB_TRACE_JOINT=1 combat run."""
import re
import sys
from pathlib import Path
from collections import defaultdict

def swings(lines):
    previous, tick = "", -1
    pose = []
    for line in lines:
        match = re.search(r"\[CRB-elbow\] (\w+) (\d+) (-?\d+)", line)
        if not match:
            continue
        act, frame, angle = match.groups()
        frame, angle = int(frame), int(angle)
        if act != previous or frame < tick:
            if pose:
                yield previous, pose
            pose = []
        if act in ("LIGHT", "HEAVY", "RIPOSTE"):
            pose.append((frame, angle))
        previous, tick = act, frame
    if pose:
        yield previous, pose

def main(log):
    counts = defaultdict(int)
    with Path(log).open(encoding="utf-8", errors="replace") as stream:
        for name, samples in swings(stream):
            frames = len({t for t, _ in samples})
            peak = max(range(len(samples)), key=lambda i: samples[i][1])
            high = samples[peak][1]
            low = min(a for t, a in samples[peak:])
            if frames < 3:
                continue
            print(f"{name:8} {frames:2} ticks    {high:3} -> {low:3} degrees")
            if high - low >= 40:
                counts[name] += 1
    if not counts["LIGHT"] or not counts["HEAVY"]:
        raise SystemExit("Need a measured fold and release in both light and heavy attacks.")
    print("Verified on skin geometry", dict(counts))

if __name__ == "__main__":
    main(sys.argv[1])
