#!/usr/bin/env python3
"""CPU time of ./puhuja against a reference binary: alternating pairs, so that a load on the machine meets both alike.
  tools/bench.py REFERENCE [--pairs 8]        (make bench BITREF=path/to/other/puhuja)
Prints seconds of CPU per second of audio and the median ratio new / reference (below 1: faster), both voices."""
import argparse, os, resource, statistics, subprocess, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
TEXT = (ROOT / "kennedy.txt").read_text(encoding="utf-8")[:400]


def cpu(binary, voice):
    before = resource.getrusage(resource.RUSAGE_CHILDREN)
    raw = subprocess.run([binary, "-en", "-r", *voice], input=TEXT.encode(), stdout=subprocess.PIPE, check=True,
                         env=dict(os.environ, PUHUJA_PARAMS=os.devnull, PUHUJA_SEED="1", ROOM_LEVEL="0")).stdout
    after = resource.getrusage(resource.RUSAGE_CHILDREN)
    return (after.ru_utime - before.ru_utime) / (len(raw) / 4 / 48000)


ap = argparse.ArgumentParser()
ap.add_argument("reference")
ap.add_argument("--pairs", type=int, default=8)
a = ap.parse_args()
if not os.access(a.reference, os.X_OK):
    sys.exit(f"bench: no reference binary '{a.reference}' (make bench BITREF=...)")
for voice in ([], ["-female"]):
    new, ref = [], []
    for i in range(a.pairs):
        for binary, out in ((ROOT / "puhuja", new), (a.reference, ref))[:: 1 if i % 2 else -1]:
            out.append(cpu(binary, voice))
    ratio = [n / r for n, r in zip(new, ref)]
    print(f"bench {'female' if voice else 'male  '}: new {statistics.median(new):.3f}, reference {statistics.median(ref):.3f} CPU s per s of audio; "
          f"new / reference {statistics.median(ratio):.3f} ({min(ratio):.3f}..{max(ratio):.3f})", flush=True)
