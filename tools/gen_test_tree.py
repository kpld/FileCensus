#!/usr/bin/env python3
"""
FileCensus Test Tree Generator (Milestone 2)

Generates a deterministic directory tree with controllable file count, depth,
width, extension distribution, file sizes, and modification timestamps spanning
multiple years, and writes an exact expected-values JSON for automated verification.

Usage:
  python tools/gen_test_tree.py --output D:/tmp/fc_test --files 200000 --expected expected.json
"""

import argparse
import json
import os
import random
import shutil
import sys
import time
from collections import defaultdict
from datetime import datetime, timezone

EXTENSIONS = [
    ("pdf", 10),
    ("docx", 8),
    ("xlsx", 6),
    ("txt", 12),
    ("jpg", 14),
    ("png", 10),
    ("mp4", 4),
    ("mp3", 5),
    ("zip", 5),
    ("dwg", 6),
    ("step", 3),
    ("cpp", 7),
    ("h", 5),
    ("py", 4),
    ("log", 6),
    ("TMP", 3),      # uppercase to test case-folding -> "tmp"
    ("", 4),         # no extension -> "(none)"
]


def choose_extension(rng: random.Random, pool: list[str]) -> tuple[str, str]:
    raw = rng.choice(pool)
    if not raw:
        return "", "(none)"
    return "." + raw, raw.lower()


def main() -> int:
    parser = argparse.ArgumentParser(description="Generate test directory tree and expected census JSON.")
    parser.add_argument("--output", required=True, help="Target directory for test tree (will be created/overwritten)")
    parser.add_argument("--files", type=int, default=200000, help="Total number of files to generate (default: 200000)")
    parser.add_argument("--depth", type=int, default=4, help="Maximum directory depth (default: 4)")
    parser.add_argument("--width", type=int, default=4, help="Subdirectories per directory (default: 4)")
    parser.add_argument("--seed", type=int, default=20261125, help="Random seed for reproducibility")
    parser.add_argument("--expected", required=True, help="Path to write expected JSON")
    parser.add_argument("--clean", action="store_true", help="Remove existing output directory before generating")
    args = parser.parse_args()

    out_dir = os.path.abspath(args.output)
    if os.path.exists(out_dir):
        if args.clean:
            shutil.rmtree(out_dir)
        else:
            print(f"Error: output directory already exists: {out_dir} (pass --clean to overwrite)", file=sys.stderr)
            return 1
    os.makedirs(out_dir, exist_ok=True)

    rng = random.Random(args.seed)

    # Build directory tree
    dirs = [out_dir]
    frontier = [out_dir]
    for d in range(1, args.depth + 1):
        next_frontier = []
        for parent in frontier:
            for w in range(args.width):
                sub = os.path.join(parent, f"d{d}_{w}")
                os.makedirs(sub, exist_ok=True)
                dirs.append(sub)
                next_frontier.append(sub)
        frontier = next_frontier

    # Weighted extension pool
    ext_pool: list[str] = []
    for ext, weight in EXTENSIONS:
        ext_pool.extend([ext] * weight)

    # Date span: 2018-01-01 to 2026-11-01 UTC
    t_min = int(datetime(2018, 1, 1, 0, 0, 0, tzinfo=timezone.utc).timestamp())
    t_max = int(datetime(2026, 11, 1, 0, 0, 0, tzinfo=timezone.utc).timestamp())

    # Stats tracking
    by_ext = defaultdict(lambda: {"count": 0, "sizeBytes": 0, "oldestEpoch": 2**62, "newestEpoch": -2**62})
    total_size = 0
    global_oldest = 2**62
    global_newest = -2**62

    t0 = time.perf_counter()
    print(f"Generating {args.files} files across {len(dirs)} directories in {out_dir} ...")

    # Use os.truncate to set exact file sizes quickly without writing megabytes of data
    for i in range(args.files):
        target_dir = dirs[i % len(dirs)]
        raw_ext, norm_ext = choose_extension(rng, ext_pool)
        fpath = os.path.join(target_dir, f"f_{i:07d}{raw_ext}")

        # Size distribution: mostly small (0 B - 8 KB), some medium (8 KB - 512 KB), few large (1 MB - 10 MB)
        r = rng.random()
        if r < 0.80:
            size = rng.randint(0, 8192)
        elif r < 0.98:
            size = rng.randint(8193, 524288)
        else:
            size = rng.randint(1048576, 10485760)

        mtime = rng.randint(t_min, t_max)

        fd = os.open(fpath, os.O_CREAT | os.O_WRONLY | os.O_TRUNC)
        try:
            if size > 0:
                os.ftruncate(fd, size)
        finally:
            os.close(fd)
        os.utime(fpath, (mtime, mtime))

        st = by_ext[norm_ext]
        st["count"] += 1
        st["sizeBytes"] += size
        if mtime < st["oldestEpoch"]:
            st["oldestEpoch"] = mtime
        if mtime > st["newestEpoch"]:
            st["newestEpoch"] = mtime

        total_size += size
        if mtime < global_oldest:
            global_oldest = mtime
        if mtime > global_newest:
            global_newest = mtime

        if (i + 1) % 25000 == 0 or (i + 1) == args.files:
            elapsed = time.perf_counter() - t0
            print(f"  {i + 1}/{args.files} files ({elapsed:.2f}s)")

    expected = {
        "root": out_dir,
        "totals": {
            "files": args.files,
            "sizeBytes": total_size,
            "oldestEpoch": global_oldest if args.files > 0 else 0,
            "newestEpoch": global_newest if args.files > 0 else 0,
        },
        "byExtension": {
            ext: st for ext, st in sorted(by_ext.items())
        },
    }

    os.makedirs(os.path.dirname(os.path.abspath(args.expected)), exist_ok=True)
    with open(args.expected, "w", encoding="utf-8") as f:
        json.dump(expected, f, indent=2, ensure_ascii=False)

    print(f"Done in {time.perf_counter() - t0:.2f}s. Expected JSON written to {args.expected}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
