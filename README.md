# Tactix Chess Engine

**Tactix Artist 3.0** is an open-source C++17 UCI chess engine built for **creative, aggressive, and tactical chess**. Instead of always playing the safest computer move, Tactix looks for sound sacrifices, sharp openings, and justified underpromotions—while still rejecting blunders and never dropping forced mates.

[[https://img.shields.io/badge/License-GPLv3-blue.svg]](LICENSE)
[[https://img.shields.io/badge/Language-C%2B%2B17-00599C.svg]](tactix_artist_v3_bundle/)
[[https://img.shields.io/badge/Protocol-UCI-4CAF50.svg]](#default-uci-options)
[[https://img.shields.io/badge/Platform-Linux%20%7C%20Android-lightgrey.svg]](#how-to-use-it)

---

## Highlights

- **Creative Artist Mode 3.0:** Internally evaluates the top 4 root moves even at `MultiPV=1`, favoring sound sacrifices, quiet brilliance, sharp openings (`1. e4`, `1. d4`, `1. c4`, `1. f4`), and justified underpromotions (`=N`, `=R`, `=B`) within your `Creativity Window`.
- **Blunder-Safe Sacrifices:** Built-in Sacrifice Intelligence classifies tactical sacrifices and rejects objectively losing (`BLUNDER` / `DUBIOUS`) ideas.
- **8 Playing Personalities:** Switch between distinct styles from `Universal` and `Aggressive Attacker` to `Brilliant Sacrificer`, `Tactical Trickster`, `Chaos Mode`, and more.
- **Modern Classical Search:** Bitboards, tapered evaluation, transposition table, Principal Variation Search (PVS), null-move pruning (NMP), late move reductions (LMR), and Multi-PV (1–10).
- **Mobile Friendly:** Lightweight defaults (`Hash=64`, `Threads=1`) and ready-to-use build scripts for **Android (DroidFish)** via Android NDK or Termux.

## Estimated Strength

| Test Setup | Time Control | Score / Rating |
| --- | --- | --- |
| Tactix Artist 3.0 vs `SF_2400`–`SF_3190` (100 games) | `5s + 0.05s` | **~2,460 Elo** (± 97) |
| Tactix Artist 3.0 vs `SF_2600` (2 games) | `30s + 0.5s` | **2.0 / 2** |
| Tactix Artist 3.0 vs `SF_2800` (2 games) | `30s + 0.5s` | **1.5 / 2** |

> *Ratings are internal `cutechess-cli` estimates measured against Stockfish's `UCI_LimitStrength` scale, not official CCRL or FIDE ratings.*

---

## How to Use It

Tactix is a **UCI engine**—it doesn't have its own chessboard window. You load it inside any UCI-compatible chess app on your phone or computer.

### Option 1: Play on Android (DroidFish)
1. Cross-compile `tactix-artist-arm64` (for most modern phones) or `armv7` using the scripts in `tactix_mobile/` (see `tactix_mobile/MOBILE_DROIDFISH_SETUP.md`).
2. Copy the compiled `tactix-artist-arm64` file into:
   ```text
   Internal Storage/DroidFish/uci/
(If your phone shows it as a .txt or generic file icon, that's normal—Linux/Android binaries don't have a file extension.)3. Open DroidFish → Menu (⋮) → Manage Chess Engines → Select Engine → pick tactix-artist-arm64.4. Leave Use NNUE off on mobile for best speed and battery life.Option 2: Play on Desktop (Linux / Codespaces / Chess GUI)Build the engine:Bashcd tactix_artist_v3_bundle
make -j$(nproc)
Run tests & benchmark (optional):Bash./tactix_tests
./tactix bench
Add it to any UCI GUI (Arena, CuteChess, BanksiaGUI, Scid vs. PC, etc.) by pointing the GUI to the compiled tactix executable.Option 3: Quick Terminal Check (UCI)You can also test Tactix directly from the command line:Bash./tactix
Then type:Plaintextuci
isready
position startpos moves e2e4 e7e5
go depth 8
quit
Default UCI OptionsOptionDefaultWhat It DoesArtist ModetrueEnables creative, sacrificial root move selectionCreativity Window45Max centipawn gap allowed for creative alternatives (0–120)Sacrifice Hunger80How strongly Tactix favors sound sacrificesPrefer UnderpromotionstrueAllows justified =N, =R, =B promotionsSharp OpeningstrueFavors active central and flank openingsQuiet BrilliancetrueRewards subtle tactical/positional brillianceLog Creative MovestruePrints info string ARTIST: notes during searchHash64Transposition table size in MB (1–2048)Threads1CPU threads (1–16; keep 1 on mobile)MultiPV1Number of principal variations shownUse NNUEfalseOptional tactix_v2.nnue starter net (off by default—see note below)Why is Use NNUE off by default? The current tactix_v2.nnue holds deterministic classical-distilled starter weights and is not yet trained on real games or updated incrementally per move. Keeping it off keeps Tactix faster and sharper, especially on phones.Project StructureChess/
├── tactix_artist_v3_bundle/   # Desktop engine source (src/), tests/, scripts/, Makefile, assets
├── tactix_mobile/             # Android/DroidFish Makefile.mobile, NDK & Termux build scripts
├── LICENSE                    # GNU GPL v3.0 license
├── NOTICE                     # Authorship & GPL-3.0 notice
├── PROVENANCE.md              # Source independence & verified SHA-256 asset cards
├── THIRD-PARTY-NOTICES.md     # External build/test tools (not bundled)
└── README.md
Contributing & LicensePull requests, bug reports, game PGNs, and engine-testing results are always welcome!Tactix is free software licensed under the GNU General Public License v3.0 (GPL-3.0-or-later). Anyone may use, study, modify, and share it—and any modified version you distribute must also remain open-source under GPL-3.0. See LICENSE, NOTICE, and PROVENANCE.md for full details.External tools such as Android NDK, cutechess-cli, Stockfish (used strictly as a test opponent), and DroidFish are not included in this repository
