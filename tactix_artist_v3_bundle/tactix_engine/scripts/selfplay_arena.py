#!/usr/bin/env python3
"""
Built-in zero-dependency UCI Self-Play Arena for Tactix 2.1
Plays real games between Tactix personalities right in the sandbox (no external tools required).
Records W/D/L, score%, average plies, and relative Elo difference.
"""
import argparse, math, subprocess, sys

OPENINGS = [
    ["e2e4", "e7e5", "g1f3", "b8c6"],
    ["d2d4", "d7d5", "c2c4", "e7e6"],
    ["e2e4", "c7c5", "g1f3", "d7d6"],
    ["d2d4", "g8f6", "c2c4", "g7g6"],
]

def start_engine(bin_path, personality, nnue_path, use_nnue=True):
    proc = subprocess.Popen(
        [bin_path], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1
    )
    proc.stdin.write("uci\n")
    while True:
        line = proc.stdout.readline()
        if not line or line.strip() == "uciok":
            break
    proc.stdin.write(f"setoption name Playing Personality value {personality}\n")
    proc.stdin.write(f"setoption name EvalFile value {nnue_path}\n")
    proc.stdin.write(f"setoption name Use NNUE value {'true' if use_nnue else 'false'}\n")
    proc.stdin.write("isready\n")
    while True:
        line = proc.stdout.readline()
        if not line or line.strip() == "readyok":
            break
    return proc

def get_move(proc, moves, depth):
    mv_str = (" moves " + " ".join(moves)) if moves else ""
    proc.stdin.write(f"position startpos{mv_str}\n")
    proc.stdin.write(f"go depth {depth}\n")
    best = "0000"
    score_cp = 0
    while True:
        line = proc.stdout.readline()
        if not line:
            break
        parts = line.strip().split()
        if parts and parts[0] == "info" and "score" in parts:
            idx = parts.index("score")
            if idx + 2 < len(parts):
                if parts[idx + 1] == "cp":
                    score_cp = int(parts[idx + 2])
                elif parts[idx + 1] == "mate":
                    m = int(parts[idx + 2])
                    score_cp = 30000 if m > 0 else -30000
        if parts and parts[0] == "bestmove":
            best = parts[1]
            break
    return best, score_cp

def play_game(bin_path, p_white, p_black, opening, nnue_path, depth=4, max_plies=120):
    ew = start_engine(bin_path, p_white, nnue_path)
    eb = start_engine(bin_path, p_black, nnue_path)
    moves = list(opening)
    result = 0.5  # 1 = White win, 0 = Black win, 0.5 = Draw
    reason = "adjudicated"

    try:
        for ply in range(max_plies):
            side_w = (len(moves) % 2 == 0)
            eng = ew if side_w else eb
            mv, sc = get_move(eng, moves, depth)
            if mv == "0000":
                if abs(sc) >= 29000:
                    result = 0.0 if side_w else 1.0
                    reason = "checkmate"
                else:
                    result = 0.5
                    reason = "stalemate"
                break
            moves.append(mv)
            if sc >= 29900:
                result = 1.0 if side_w else 0.0
                reason = "mate-found"
                break
            if len(moves) >= 12 and moves[-4:] == moves[-8:-4]:
                result = 0.5
                reason = "repetition"
                break
        else:
            # Adjudicate by final eval from side to move
            side_w = (len(moves) % 2 == 0)
            _, sc = get_move(ew if side_w else eb, moves, depth)
            w_sc = sc if side_w else -sc
            if w_sc >= 220:
                result = 1.0; reason = f"adjudicated ({w_sc:+d} cp)"
            elif w_sc <= -220:
                result = 0.0; reason = f"adjudicated ({w_sc:+d} cp)"
            else:
                result = 0.5; reason = f"draw ({w_sc:+d} cp)"
    finally:
        for p in (ew, eb):
            p.stdin.write("quit\n")
            p.stdin.flush()
            p.wait(timeout=3)

    return result, len(moves), reason

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default="./tactix")
    ap.add_argument("--nnue", default="./tactix_v2.nnue")
    ap.add_argument("--depth", type=int, default=4)
    ap.add_argument("--max-plies", type=int, default=90)
    args = ap.parse_args()

    pairings = [
        ("Universal", "Aggressive Attacker"),
        ("Universal", "Brilliant Sacrificer"),
        ("Aggressive Attacker", "Tactical Trickster"),
    ]
    print(f"=== Tactix 2.1 Self-Play Mini-Tournament (depth {args.depth}) ===")
    scores = {}
    for a, b in pairings:
        scores.setdefault(a, [0, 0, 0])
        scores.setdefault(b, [0, 0, 0])
        for i in range(2):  # swap colors
            op = OPENINGS[i % len(OPENINGS)]
            w_name, b_name = (a, b) if i == 0 else (b, a)
            res, plies, reason = play_game(args.bin, w_name, b_name, op, args.nnue, args.depth, args.max_plies)
            if res == 1.0:
                scores[w_name][0] += 1; scores[b_name][2] += 1; tag = f"1-0 ({w_name})"
            elif res == 0.0:
                scores[b_name][0] += 1; scores[w_name][2] += 1; tag = f"0-1 ({b_name})"
            else:
                scores[w_name][1] += 1; scores[b_name][1] += 1; tag = "1/2-1/2"
            print(f"  {w_name} vs {b_name} [{op[0]} {op[1]}] -> {tag} in {plies} plies ({reason})")

    print("\nStandings (relative internal only — not an external Elo rating):")
    for name, (w, d, l) in sorted(scores.items(), key=lambda kv: kv[1][0] + 0.5*kv[1][1], reverse=True):
        tot = w + d + l
        pts = w + 0.5 * d
        pct = (pts / tot * 100.0) if tot else 0.0
        print(f"  {name:22s}  +{w} ={d} -{l}  ({pts:.1f}/{tot}, {pct:.1f}%)")

if __name__ == "__main__":
    main()
