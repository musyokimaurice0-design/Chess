# Tactix Chess Engine (Artist 3.0)

[![License: GPLv3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)
[![Language: C++17](https://img.shields.io/badge/Language-C%2B%2B17-00599C.svg)](https://isocpp.org/)
[![Protocol: UCI](https://img.shields.io/badge/Protocol-UCI-4CAF50.svg)](https://www.w3.org/TR/uci/)
[![Platform: Linux | Android](https://img.shields.io/badge/Platform-Linux%20%7C%20Android-lightgrey.svg)](tactix_mobile/MOBILE_DROIDFISH_SETUP.md)

**Pure handcrafted evaluation. Bold, human-feeling chess.**

Tactix Artist 3.0 is an open-source C++17 chess engine built with **100% handcrafted evaluation rules**—no neural-network guesswork driving its taste. Instead of always picking the quietest "safe" move, it looks for sound sacrifices, sharp openings (`e4`, `d4`, `c4`, `f4`), and useful underpromotions (`=N`, `=R`, `=B`), while still rejecting blunders and never dropping forced mates.

---

## Why Tactix Stands Out

* **Pure Handcrafted Evaluation:** Every positional judgment comes from explicit chess rules and tapered scoring—no big black-box model required.
* **Creative Artist Mode 3.0:** Checks the top 4 root moves internally (even at MultiPV = 1) to reward sound sacrifices and quiet brilliance inside your Creativity Window.
* **Blunder-Safe Sacrifices:** Built-in Sacrifice Intelligence filters out objectively bad (`BLUNDER` / `DUBIOUS`) ideas.
* **8 Playing Personalities:** Switch styles on the fly—including Universal, Aggressive Attacker, Brilliant Sacrificer, Tactical Trickster, and Chaos Mode.
* **Fast Classical Search:** Bitboards, transposition tables, Principal Variation Search (PVS), null-move pruning, late move reductions, and Multi-PV (1–10).
* **Phone-Ready Defaults:** Starts light (`Hash=64`, `Threads=1`) with build scripts for Android.

---

## Estimated Strength

| Test Setup | Time Control | Result / Estimate |
| :--- | :--- | :--- |
| vs. SF_2400–SF_3190 (100 games) | 5s + 0.05s | ~2,460 Elo (± 97) |
| vs. SF_2600 (2 games) | 30s + 0.5s | 2.0 / 2 |
| vs. SF_2800 (2 games) | 30s + 0.5s | 1.5 / 2 |

> **Note:** `SF` = Stockfish. These are internal `cutechess-cli` estimates against Stockfish's `UCI_LimitStrength` scale, not official FIDE or CCRL ratings.

---

## How to Use It

Tactix uses the **UCI protocol**—it does not include a chessboard window. Load it into any UCI-compatible chess app on Android or desktop.

### 1. Android (DroidFish)
1. Build `tactix-artist-arm64` (most modern phones) or `armv7` using `tactix_mobile/` (see `tactix_mobile/MOBILE_DROIDFISH_SETUP.md`).
2. Copy the binary to `Internal Storage/DroidFish/uci/`. *(No file extension is normal; if your phone labels it as a generic or `.txt` file, leave it alone.)*
3. Open **DroidFish** → **Menu (⋮)** → **Manage Chess Engines** → **Select Engine** → choose `tactix-artist-arm64`.
4. Leave **Use NNUE** off for better speed and battery life.

### 2. Desktop (Linux / Codespaces / GUI)
1. Build the engine (and optionally run tests and benchmarks).
2. Point any UCI GUI—such as Arena, CuteChess, BanksiaGUI, or Scid vs. PC—to the compiled `tactix` binary.

### 3. Quick Terminal Check
Run the compiled `tactix` binary directly in your terminal to send UCI commands (`uci`, `isready`, `go depth 12`) and confirm it responds.

---

## Why Is `Use NNUE` Off by Default?

Tactix's core identity is **pure handcrafted evaluation**. The optional `tactix_v2.nnue` file only holds deterministic, classical-distilled starter weights—it is not trained on real games or updated per move. Keeping NNUE off preserves Tactix's handcrafted character, speed, and battery life.

---

## Contributing & License

Pull requests, bug reports, PGNs, and test results are welcome.

Licensed under **GPL-3.0-or-later**. You can use, study, modify, and share Tactix, and distributed modifications must stay open-source under GPL-3.0. See `LICENSE`, `NOTICE`, and `PROVENANCE.md` for details.

Third-party tools (Android NDK, `cutechess-cli`, Stockfish as a test opponent, and DroidFish) are not bundled in this repository; see the project docs for setup notes.
