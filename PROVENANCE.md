# Tactix Source & Asset Provenance

**Project:** Tactix Chess Engine (`Tactix Artist 3.0`)
**Owner:** Tactix Engine Project (`musyokimaurice0-design`)
**Date:** 2026-12-31

## Engine Source
Independent C++17 implementation using standard classical algorithms (bitboards, PVS/alpha-beta, TT, NMP, LMR, SEE, tapered eval). Automated similarity audit against Stockfish, Ethereal, and Berserk reported zero normalized implementation matches.

## `tactix_v2.nnue`
- Format: `TXNN` v1 (`768 -> 64 -> 1`, INT16/INT32, ClippedReLU `[0, 255]`)
- Size: `98,720` bytes | SHA-256: `fabe96e069ae30dad36d7d8fd5cc0bf495e09c43205a624d124a4ae6e5165d5e`
- FNV-1a checksum: `0x3da6fa7ef214cba9` (valid) | Non-zero FT weights: `640 / 49,152`
- Generated deterministically by `nnue::init_default()` in `src/nnue.cpp` (zero external weights/training data). `Use NNUE` defaults to `false`.

## `tactix_v2.txw`
- Format: `TXW1` v1
- Size: `216` bytes | SHA-256: `0e7f8d37a6a918e0ded1c4be55209dba9d1483a2025104d72e38b7472932c54f`
- FNV-1a checksum: `0x3cb03c6e8d169519` (valid)
- Serialized from default `TactixWeights` in `src/weights.h` (zero external data).
