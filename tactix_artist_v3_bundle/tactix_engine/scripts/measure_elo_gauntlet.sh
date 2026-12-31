#!/usr/bin/env bash
# Measure Tactix's approximate Elo with a calibrated Stockfish gauntlet via cutechess-cli.
# Usage:
#   chmod +x scripts/measure_elo_gauntlet.sh
#   ./scripts/measure_elo_gauntlet.sh

set -euo pipefail

ENGINE_BIN="$(pwd)/tactix"
NNUE_FILE="$(pwd)/tactix_v2.nnue"
SF_BIN="${SF_BIN:-$(command -v stockfish || true)}"
GAMES="${GAMES:-20}"
TC="${TC:-10+0.1}"
PERSONALITY="${PERSONALITY:-Tactical Trickster}"
PGN_OUT="$(pwd)/tactix_elo_gauntlet.pgn"

if ! command -v cutechess-cli >/dev/null 2>&1; then
  echo "ERROR: cutechess-cli not found. Install with: sudo apt install -y cutechess"
  exit 1
fi
if [[ -z "$SF_BIN" ]]; then
  echo "ERROR: stockfish not found. Install with: sudo apt install -y stockfish"
  exit 1
fi

echo "=== Tactix 2.1 Stockfish Elo Gauntlet ==="
echo "Tactix:      $ENGINE_BIN (Personality: $PERSONALITY)"
echo "Stockfish:   $SF_BIN"
echo "Games/level: $GAMES | TC: $TC"
echo "PGN output:  $PGN_OUT"
echo ""

cutechess-cli \
  -engine name="Tactix_2.1" cmd="$ENGINE_BIN" \
    option.Hash=64 option.EvalFile="$NNUE_FILE" option."Use NNUE"=true \
    option."Playing Personality"="$PERSONALITY" \
  -engine name="SF_1500" cmd="$SF_BIN" \
    option.Hash=32 option.UCI_LimitStrength=true option.UCI_Elo=1500 \
  -engine name="SF_1800" cmd="$SF_BIN" \
    option.Hash=32 option.UCI_LimitStrength=true option.UCI_Elo=1800 \
  -engine name="SF_2000" cmd="$SF_BIN" \
    option.Hash=32 option.UCI_LimitStrength=true option.UCI_Elo=2000 \
  -engine name="SF_2200" cmd="$SF_BIN" \
    option.Hash=32 option.UCI_LimitStrength=true option.UCI_Elo=2200 \
  -each proto=uci tc="$TC" \
  -tournament gauntlet -games "$GAMES" -repeat -recover -concurrency 2 \
  -pgnout "$PGN_OUT" -ratinginterval 10
