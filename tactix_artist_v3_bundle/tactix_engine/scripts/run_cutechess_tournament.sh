#!/usr/bin/env bash
# Ready-to-run cutechess-cli tournament configuration for Tactix 2.1
# Requirements: cutechess-cli installed on your machine (and optionally Stockfish / another UCI reference engine).
#
# Usage:
#   chmod +x scripts/run_cutechess_tournament.sh
#   ./scripts/run_cutechess_tournament.sh
#   ./scripts/run_cutechess_tournament.sh /path/to/reference_engine 1800

set -euo pipefail

ENGINE_BIN="$(pwd)/tactix"
NNUE_FILE="$(pwd)/tactix_v2.nnue"
REF_ENGINE="${1:-}"
REF_ELO="${2:-2000}"
PGN_OUT="$(pwd)/tactix_tournament.pgn"
GAMES="${GAMES:-40}"
TC="${TC:-10+0.1}"

if ! command -v cutechess-cli >/dev/null 2>&1; then
  echo "ERROR: cutechess-cli is not installed."
  echo "Install on Debian/Ubuntu: sudo apt install cutechess"
  echo "Or build from source: https://github.com/cutechess/cutechess"
  echo "Tip: Run 'python3 scripts/selfplay_arena.py' for the built-in Python UCI arena."
  exit 1
fi

echo "=== Tactix 2.1 cutechess-cli Tournament ==="
echo "Engine: $ENGINE_BIN"
echo "NNUE:   $NNUE_FILE"
echo "TC:     $TC | Games per pairing: $GAMES"
echo "PGN:    $PGN_OUT"

if [[ -n "$REF_ENGINE" ]]; then
  echo "Mode:   Gauntlet vs reference engine ($REF_ENGINE)"
  cutechess-cli \
    -engine name="Tactix_2.1_Universal" cmd="$ENGINE_BIN" \
      option.Hash=64 option.EvalFile="$NNUE_FILE" option."Use NNUE"=true \
      option."Playing Personality"="Universal" \
    -engine name="Tactix_2.1_Brilliant" cmd="$ENGINE_BIN" \
      option.Hash=64 option.EvalFile="$NNUE_FILE" option."Use NNUE"=true \
      option."Playing Personality"="Brilliant Sacrificer" \
    -engine name="RefEngine" cmd="$REF_ENGINE" \
      option.Hash=64 \
    -each proto=uci tc="$TC" \
    -games "$GAMES" -repeat -recover -concurrency 2 \
    -pgnout "$PGN_OUT" -ratinginterval 10
else
  echo "Mode:   Internal 4-Personality Round-Robin"
  cutechess-cli \
    -engine name="Tactix_Universal" cmd="$ENGINE_BIN" \
      option.Hash=64 option.EvalFile="$NNUE_FILE" option."Use NNUE"=true \
      option."Playing Personality"="Universal" \
    -engine name="Tactix_Aggressive" cmd="$ENGINE_BIN" \
      option.Hash=64 option.EvalFile="$NNUE_FILE" option."Use NNUE"=true \
      option."Playing Personality"="Aggressive Attacker" \
    -engine name="Tactix_Brilliant" cmd="$ENGINE_BIN" \
      option.Hash=64 option.EvalFile="$NNUE_FILE" option."Use NNUE"=true \
      option."Playing Personality"="Brilliant Sacrificer" \
    -engine name="Tactix_Trickster" cmd="$ENGINE_BIN" \
      option.Hash=64 option.EvalFile="$NNUE_FILE" option."Use NNUE"=true \
      option."Playing Personality"="Tactical Trickster" \
    -each proto=uci tc="$TC" \
    -tournament round-robin -games "$GAMES" -repeat -recover -concurrency 2 \
    -pgnout "$PGN_OUT" -ratinginterval 10
fi
