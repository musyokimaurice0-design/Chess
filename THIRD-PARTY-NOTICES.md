# Third-Party Notices

First-party Tactix source does **not** include third-party chess engines or external `.nnue` weights. External tools referenced by scripts (not bundled):

- **Android NDK (r26d)** — Used by `scripts/build_android_ndk.sh` for ARM cross-compilation. Excluded from Git via `.gitignore`; upstream licenses (LLVM/Clang, libc++, GoogleTest BSD-3-Clause, Python 3.10, Vulkan/SPIR-V, simpleperf) remain separate.
- **GNU Make / `g++` / Clang / Python 3** — Build and helper-script tools.
- **`cutechess-cli` & Stockfish** — External tournament runner and opponent only.
- **DroidFish** — Compatible Android UCI GUI (not bundled).
