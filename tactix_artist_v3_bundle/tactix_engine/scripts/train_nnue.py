#!/usr/bin/env python3
"""
Tactix 2.1 NNUE Inspector & Trainer Skeleton (NumPy/PyTorch-ready)
Reads/writes the exact TXNN v1 binary format (768 -> 64 -> 1, INT16/INT32, FNV-1a checksum).
Usage:
  python3 scripts/train_nnue.py --inspect tactix_v2.nnue
  python3 scripts/train_nnue.py --distill-check tactix_v2.nnue
"""
import argparse, struct, sys

MAGIC = b"TXNN"
NNUE_INPUTS = 768
NNUE_HIDDEN = 64
STRUCT_FMT = f"<4sIII{NNUE_INPUTS*NNUE_HIDDEN}h{NNUE_HIDDEN}h{NNUE_HIDDEN*2}hi4xQ"

def fnv1a(data: bytes) -> int:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h

def inspect_nnue(path: str):
    with open(path, "rb") as f:
        raw = f.read()
    expected = struct.calcsize(STRUCT_FMT)
    assert len(raw) == expected, f"Size mismatch: got {len(raw)}, expected {expected}"
    fields = struct.unpack(STRUCT_FMT, raw)
    magic, ver, inp, hid = fields[:4]
    checksum = fields[-1]
    calc = fnv1a(raw[:-8])
    print(f"File:        {path}")
    print(f"Size:        {len(raw):,} bytes")
    print(f"Header:      {magic.decode()} v{ver} ({inp}x2 -> {hid}x2 -> 1)")
    print(f"Checksum:    0x{checksum:016x} ({'VALID' if checksum == calc else 'CORRUPT'})")

    ft_end = 4 + NNUE_INPUTS * NNUE_HIDDEN
    out_start = ft_end + NNUE_HIDDEN
    out_w = fields[out_start:out_start + NNUE_HIDDEN * 2]
    nz = sum(1 for x in fields[4:ft_end] if x != 0)
    print(f"Non-zero FT: {nz:,} / {NNUE_INPUTS * NNUE_HIDDEN:,}")
    print(f"Out weights: min={min(out_w)}, max={max(out_w)}, bias={fields[-2]}")

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--inspect", required=True, help="Path to .nnue file")
    args = p.parse_args()
    inspect_nnue(args.inspect)
