#include "tactical.h"
#include "movegen.h"
#include <algorithm>
#include <sstream>

namespace tactix {

namespace {
    int count_attacked_valuable_targets(const Board& board, Square from, Color us) {
        Color them = ~us;
        Piece p = board.piece_on(from);
        if (p == NO_PIECE) return 0;
        PieceType pt = type_of(p);
        Bitboard att = (pt == PAWN) ? pawn_attacks(us, from) : attacks_bb(pt, from, board.occupied());
        Bitboard targets = att & board.pieces(them);

        int hits = 0;
        while (targets) {
            Square sq = pop_lsb(targets);
            PieceType tpt = type_of(board.piece_on(sq));
            bool undefended = !board.is_square_attacked(sq, them);
            if (tpt == KING || PIECE_VALUE_SIMPLE[tpt] > PIECE_VALUE_SIMPLE[pt] || (undefended && tpt != PAWN)) {
                hits++;
            }
        }
        return hits;
    }

    bool detects_pin_or_skewer(const Board& board, Square from, Color us) {
        Color them = ~us;
        Piece p = board.piece_on(from);
        PieceType pt = type_of(p);
        if (pt != BISHOP && pt != ROOK && pt != QUEEN) return false;

        Square enemy_king = board.king_square(them);
        Bitboard enemy_high = board.pieces(them, QUEEN) | board.pieces(them, ROOK) | square_bb(enemy_king);
        Bitboard occ = board.occupied();
        Bitboard rays = (pt == BISHOP) ? bishop_attacks(from, occ) :
                        (pt == ROOK)   ? rook_attacks(from, occ) : queen_attacks(from, occ);
        Bitboard first_hits = rays & board.pieces(them);
        while (first_hits) {
            Square s = pop_lsb(first_hits);
            Bitboard occ_no_s = occ ^ square_bb(s);
            Bitboard xray = (pt == BISHOP) ? bishop_attacks(from, occ_no_s) :
                            (pt == ROOK)   ? rook_attacks(from, occ_no_s) : queen_attacks(from, occ_no_s);
            if ((xray & ~rays) & enemy_high) {
                return true;
            }
        }
        return false;
    }
}

TacticalReport tactical::analyze_move(Board& board, Move m, Score eval_before, Score eval_after, bool is_best_move) {
    TacticalReport rep;
    if (!m.is_ok()) return rep;

    Color us = board.side();
    Color them = ~us;
    Square from = m.from();
    Square to = m.to();
    Piece moving = board.piece_on(from);
    if (moving == NO_PIECE) return rep;

    PieceType moving_pt = type_of(moving);
    bool is_cap = board.is_capture(m);
    bool was_in_check = board.in_check(us);

    // Check if an opponent's piece was already attacking one of our high-value pieces (zwischenzug check)
    bool our_queen_attacked = (board.pieces(us, QUEEN) != 0) &&
                              board.is_square_attacked(lsb(board.pieces(us, QUEEN)), them);

    // Check distance relative to enemy king before & after
    Square enemy_king = board.king_square(them);
    int dist_before = SquareDistance[from][enemy_king];
    int dist_after = SquareDistance[to][enemy_king];

    // Check rank retreat (moving backward relative to our side)
    bool is_retreat = (relative_rank(us, to) < relative_rank(us, from)) && !is_cap && moving_pt != KING;

    UndoInfo u;
    if (!board.make_move(m, u)) return rep;

    // 1. Check / double check / discovered check
    if (board.in_check(them)) {
        rep.gives_check = true;
        Bitboard checkers = board.attackers_to(enemy_king) & board.pieces(us);
        if (more_than_one(checkers)) {
            rep.is_double_check = true;
            rep.motifs.push_back("double check");
            rep.trickiness_score += 32;
        } else if (checkers && lsb(checkers) != to) {
            rep.creates_discovered_attack = true;
            rep.motifs.push_back("discovered check");
            rep.trickiness_score += 28;
        } else {
            rep.motifs.push_back("check");
            rep.trickiness_score += 8;
        }
    }

    // 2. Discovered attack on enemy queen or rook
    if (!rep.creates_discovered_attack && (board.pieces(them, QUEEN) || board.pieces(them, ROOK))) {
        Bitboard after_occ = board.occupied();
        Bitboard before_occ = after_occ | square_bb(from);
        Bitboard sliders = board.pieces(us, BISHOP) | board.pieces(us, ROOK) | board.pieces(us, QUEEN);
        Bitboard high_targets = board.pieces(them, QUEEN) | board.pieces(them, ROOK);
        while (sliders) {
            Square s = pop_lsb(sliders);
            if (s == to) continue;
            PieceType spt = type_of(board.piece_on(s));
            Bitboard att_after = attacks_bb(spt, s, after_occ);
            Bitboard att_before = attacks_bb(spt, s, before_occ);
            if ((att_after & ~att_before) & high_targets) {
                rep.creates_discovered_attack = true;
                rep.motifs.push_back("discovered attack");
                rep.trickiness_score += 24;
                break;
            }
        }
    }

    // 3. Fork / multiple threats
    int hits = count_attacked_valuable_targets(board, to, us);
    if (hits >= 2) {
        rep.creates_fork = true;
        rep.creates_multiple_threats = true;
        rep.motifs.push_back(rep.gives_check ? "royal fork" : "fork / double threat");
        rep.trickiness_score += 25;
    }

    // 4. Pin / skewer creation
    if (detects_pin_or_skewer(board, to, us)) {
        rep.creates_pin = true;
        rep.motifs.push_back("pin / skewer");
        rep.trickiness_score += 16;
    }

    // 5. King zone pressure
    if (square_bb(to) & KingZoneBB[them][enemy_king]) {
        rep.attacks_enemy_king = true;
        if (dist_after < dist_before) rep.trickiness_score += 8;
    }

    // 6. Quiet tactical move
    if (!is_cap && !rep.gives_check && (rep.creates_fork || rep.creates_pin || rep.creates_discovered_attack || (eval_after - eval_before >= 40))) {
        rep.is_quiet_tactic = true;
        rep.motifs.push_back("quiet tactical move");
        rep.trickiness_score += 20;
    }

    // 7. Unusual tactical retreat
    if (is_retreat && (rep.creates_fork || rep.creates_pin || rep.creates_discovered_attack || rep.attacks_enemy_king || (is_best_move && eval_after >= eval_before + 30))) {
        rep.is_unusual_retreat = true;
        rep.motifs.push_back("tactical retreat");
        rep.trickiness_score += 15;
    }

    // 8. Defensive resource (escaping danger / saving position / finding counter-threat under pressure)
    if (eval_before <= -80 && eval_after >= eval_before + 100) {
        rep.is_defensive_resource = true;
        rep.motifs.push_back("defensive resource");
        rep.trickiness_score += 24;
    } else if (was_in_check && eval_after >= -40) {
        rep.is_defensive_resource = true;
    }

    // 9. Zwischenzug candidate (ignoring threat to our queen/material to deliver a check or bigger threat)
    if (our_queen_attacked && !is_cap && (rep.gives_check || rep.creates_fork || eval_after >= eval_before)) {
        rep.is_zwischenzug = true;
        rep.motifs.push_back("zwischenzug");
        rep.trickiness_score += 24;
    }

    // 10. Overloaded defender hint (attacking a square defended by a piece already defending another attacked piece)
    Bitboard enemy_kzone_def = KingZoneBB[them][enemy_king];
    Bitboard attacking_kzone = attacks_bb(moving_pt, to, board.occupied()) & enemy_kzone_def;
    if (attacking_kzone && (rep.creates_multiple_threats || rep.gives_check)) {
        rep.exploits_overload = true;
        rep.motifs.push_back("defender pressure");
        rep.trickiness_score += 10;
    }

    board.unmake_move(m, u);

    rep.trickiness_score = std::min(rep.trickiness_score, 100);
    rep.is_tricky = (rep.trickiness_score >= 22) && !rep.motifs.empty();

    if (rep.motifs.empty()) {
        rep.explanation = is_cap ? "Direct tactical capture" : "Positional/developing move";
    } else {
        std::ostringstream ss;
        for (size_t i = 0; i < rep.motifs.size(); ++i) {
            if (i > 0) ss << ", ";
            ss << rep.motifs[i];
        }
        rep.explanation = ss.str();
    }

    return rep;
}

} // namespace tactix
