# Tactix Chess Engine (Tactix Artist 3.0)

**Tactix** is an independent, proprietary C++17 UCI chess engine built for creative, sacrificial, and tactical play—prioritizing sound sacrifices, sharp openings, and justified underpromotions without blundering.

> **License:** All Rights Reserved (closed-source). See [LICENSE](LICENSE), [NOTICE](NOTICE), and [PROVENANCE.md](PROVENANCE.md).

## Key Features

- **Bitboard Engine & Search:** Tapered evaluation, transposition table, Principal Variation Search (PVS), null-move pruning (NMP), late move reductions (LMR), and Multi-PV support (1–10).
- **Artist Mode 3.0:** Evaluates the top 4 root moves internally at `MultiPV=1`, favoring sound sacrifices, sharp openings (`e4`/`d4`/`c4`/`f4`), quiet brilliance, and justified underpromotions (`=N`/`=R`/`=B`) within `Creativity Window` while rejecting unsound blunders.
- **Sacrifice Intelligence & Personalities:** Automated sacrifice classification, tricky move detection, and 8 selectable playing personalities.
- **Tactix 2.0 Intelligence Modules:** Granular ON/OFF UCI toggles, analysis intensity presets, and portable classical parameters (`tactix_v2.txw`).
- **Mobile Ready (Android / DroidFish):** Cross-compilable ARM64/ARMv7 build scripts via Android NDK or native Termux builds.

## Repository Layout

- `tactix_artist_v3_bundle/` — Desktop source code (`src/`), tests (`tests/`), helper scripts (`scripts/`), `Makefile`, and assets (`tactix_v2.txw`, `tactix_v2.nnue`).
- `tactix_mobile/` — Mobile build configuration (`Makefile.mobile`, `MOBILE_DROIDFISH_SETUP.md`, Android NDK & Termux build scripts).
- `LICENSE` / `NOTICE` — Proprietary license and authorship statement.
- `PROVENANCE.md` — Source and binary asset provenance with verified SHA-256 hashes.
- `THIRD-PARTY-NOTICES.md` — External build and testing tools (not bundled).

## Quick Build & Test

### Desktop (Linux / Codespaces)
```bash
cd tactix_artist_v3_bundle
make -j$(nproc)
./tactix_tests
./tactix bench
Android (DroidFish)Follow tactix_mobile/MOBILE_DROIDFISH_SETUP.md to cross-compile tactix-artist-arm64 / armv7 with Android NDK (or build natively in Termux), then copy the binary into Internal Storage/DroidFish/uci/.Default UCI OptionsOptionDefaultNotesHash64MB (1–2048)Threads1Single-threaded by default (mobile-friendly)Artist ModetrueEnables creative root move selectionCreativity Window45Centipawn window for creative choicesSacrifice Hunger80Preference for sound tactical sacrificesPrefer UnderpromotionstrueAllows justified =N/=R/=B promotionsSharp OpeningstrueFavors active central/flank openingsUse NNUEfalseOptional TXNN v1 starter net (tactix_v2.nnue); left off by default pending real-game training & incremental updatesStrength NotesInternal cutechess-cli testing against Stockfish (UCI_LimitStrength scale, tc=5+0.05) measured Tactix Artist 3.0 around 2,460 Elo (± 97 across 100 games vs SF_2400–SF_3190). At tc=30+0.5 (10-game sample), Tactix scored 2.0/2 vs SF_2600 and 1.5/2 vs SF_2800. These are internal Stockfish UCI_Elo estimates, not official CCRL or FIDE ratings.DistributionThis repository is proprietary and closed-source. External tools such as Android NDK, cutechess-cli, Stockfish (used strictly as a test opponent), and DroidFish are not bundled here; see THIRD-PARTY-NOTICES.md.
