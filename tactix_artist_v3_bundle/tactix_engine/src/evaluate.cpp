#include "evaluate.h"
#include "endgame.h"
#include "nnue.h"
#include <algorithm>
#include <cstdlib>

namespace tactix {

namespace {

// Tapered piece-square tables (from WHITE's perspective, index 0 = a1 .. 63 = h8)
// Wait: easier to write visually from rank 8 down to rank 1, then flip index when querying!
constexpr int PAWN_MG[64] = {
      0,   0,   0,   0,   0,   0,   0,   0,
     50,  50,  50,  50,  50,  50,  50,  50,
     14,  16,  24,  34,  34,  24,  16,  14,
      6,   8,  14,  28,  28,  14,   8,   6,
      2,   4,  10,  24,  24,  10,   4,   2,
      4,  -2,  -6,   4,   4,  -6,  -2,   4,
      4,  10,  10, -20, -20,  10,  10,   4,
      0,   0,   0,   0,   0,   0,   0,   0
};

constexpr int PAWN_EG[64] = {
      0,   0,   0,   0,   0,   0,   0,   0,
     80,  80,  80,  80,  80,  80,  80,  80,
     48,  48,  48,  48,  48,  48,  48,  48,
     28,  28,  28,  28,  28,  28,  28,  28,
     12,  12,  12,  14,  14,  12,  12,  12,
      4,   4,   4,   4,   4,   4,   4,   4,
      0,   0,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,   0,   0
};

constexpr int KNIGHT_MG[64] = {
    -50, -40, -30, -30, -30, -30, -40, -50,
    -40, -20,   0,   5,   5,   0, -20, -40,
    -30,   5,  14,  20,  20,  14,   5, -30,
    -30,   6,  18,  24,  24,  18,   6, -30,
    -30,   4,  16,  22,  22,  16,   4, -30,
    -30,   6,  12,  16,  16,  12,   6, -30,
    -40, -20,   0,   4,   4,   0, -20, -40,
    -50, -38, -30, -30, -30, -30, -38, -50
};

constexpr int KNIGHT_EG[64] = {
    -45, -35, -25, -25, -25, -25, -35, -45,
    -35, -18,  -2,   4,   4,  -2, -18, -35,
    -25,   2,  12,  18,  18,  12,   2, -25,
    -25,   4,  16,  20,  20,  16,   4, -25,
    -25,   4,  16,  20,  20,  16,   4, -25,
    -25,   2,  12,  16,  16,  12,   2, -25,
    -35, -18,  -2,   2,   2,  -2, -18, -35,
    -45, -35, -25, -25, -25, -25, -35, -45
};

constexpr int BISHOP_MG[64] = {
    -20, -10, -10, -10, -10, -10, -10, -20,
    -10,   2,   0,   0,   0,   0,   2, -10,
    -10,  10,  10,  12,  12,  10,  10, -10,
    -10,   4,  12,  14,  14,  12,   4, -10,
    -10,   8,   8,  12,  12,   8,   8, -10,
    -10,   6,   8,  10,  10,   8,   6, -10,
    -10,  10,   2,   4,   4,   2,  10, -10,
    -20, -10, -12, -10, -10, -12, -10, -20
};

constexpr int BISHOP_EG[64] = {
    -18, -10, -10, -10, -10, -10, -10, -18,
    -10,   0,   2,   2,   2,   2,   0, -10,
    -10,   6,   8,  10,  10,   8,   6, -10,
    -10,   6,  10,  12,  12,  10,   6, -10,
    -10,   6,  10,  12,  12,  10,   6, -10,
    -10,   6,   8,  10,  10,   8,   6, -10,
    -10,   2,   2,   2,   2,   2,   2, -10,
    -18, -10, -10, -10, -10, -10, -10, -18
};

constexpr int ROOK_MG[64] = {
      0,   0,   2,   4,   4,   2,   0,   0,
      8,  14,  14,  16,  16,  14,  14,   8,
     -5,   0,   0,   0,   0,   0,   0,  -5,
     -5,   0,   0,   0,   0,   0,   0,  -5,
     -5,   0,   0,   0,   0,   0,   0,  -5,
     -5,   0,   0,   2,   2,   0,   0,  -5,
     -5,   0,   0,   4,   4,   0,   0,  -5,
      0,   0,   4,   8,   8,   4,   0,   0
};

constexpr int ROOK_EG[64] = {
      2,   2,   4,   6,   6,   4,   2,   2,
      8,  12,  12,  14,  14,  12,  12,   8,
      0,   0,   0,   2,   2,   0,   0,   0,
      0,   0,   0,   2,   2,   0,   0,   0,
      0,   0,   0,   2,   2,   0,   0,   0,
      0,   0,   0,   2,   2,   0,   0,   0,
      0,   0,   0,   0,   0,   0,   0,   0,
     -4,  -2,   0,   2,   2,   0,  -2,  -4
};

constexpr int QUEEN_MG[64] = {
    -20, -10, -10,  -5,  -5, -10, -10, -20,
    -10,   0,   0,   0,   0,   0,   0, -10,
    -10,   0,   6,   6,   6,   6,   0, -10,
     -5,   0,   6,   6,   6,   6,   0,  -5,
      0,   0,   6,   6,   6,   6,   0,  -5,
    -10,   4,   6,   6,   6,   6,   0, -10,
    -10,   0,   4,   0,   0,   0,   0, -10,
    -20, -10, -10,  -5,  -5, -10, -10, -20
};

constexpr int QUEEN_EG[64] = {
    -20, -10, -10,  -5,  -5, -10, -10, -20,
    -10,   0,   4,   4,   4,   4,   0, -10,
    -10,   4,   8,   8,   8,   8,   4, -10,
     -5,   4,   8,  10,  10,   8,   4,  -5,
     -5,   4,   8,  10,  10,   8,   4,  -5,
    -10,   4,   8,   8,   8,   8,   4, -10,
    -10,   0,   4,   4,   4,   4,   0, -10,
    -20, -10, -10,  -5,  -5, -10, -10, -20
};

constexpr int KING_MG[64] = {
    -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30,
    -20, -30, -30, -40, -40, -30, -30, -20,
    -10, -20, -20, -20, -20, -20, -20, -10,
     16,  16,  -2,  -6,  -6,  -2,  16,  16,
     20,  32,  10,   0,   0,  10,  32,  20
};

constexpr int KING_EG[64] = {
    -50, -40, -30, -20, -20, -30, -40, -50,
    -30, -20, -10,   0,   0, -10, -20, -30,
    -30, -10,  20,  30,  30,  20, -10, -30,
    -30, -10,  30,  42,  42,  30, -10, -30,
    -30, -10,  30,  42,  42,  30, -10, -30,
    -30, -10,  20,  30,  30,  20, -10, -30,
    -30, -30,   0,   0,   0,   0, -30, -30,
    -50, -30, -30, -30, -30, -30, -30, -50
};

constexpr int PASSED_BONUS_MG[8] = { 0, 5, 10, 18, 32, 58, 95, 0 };
constexpr int PASSED_BONUS_EG[8] = { 0, 10, 16, 28, 52, 92, 155, 0 };

// Mobility bonuses per safe square attacked
constexpr int KNIGHT_MOB[9]  = { -16, -8, -2, 3, 8, 12, 15, 18, 20 };
constexpr int BISHOP_MOB[14] = { -16, -8, -2, 3, 7, 11, 14, 17, 19, 21, 23, 25, 26, 27 };
constexpr int ROOK_MOB[15]   = { -14, -7, -2, 2, 5, 8, 11, 13, 15, 17, 19, 20, 22, 23, 24 };
constexpr int QUEEN_MOB[28]  = {
    -10, -6, -3, -1, 1, 3, 5, 7, 9, 10, 12, 13, 14, 15,
     16, 17, 18, 19, 20, 21, 22, 22, 23, 23, 24, 24, 25, 25
};

// Attacker weights into enemy king zone
constexpr int KING_ATTACK_WEIGHT[PIECE_TYPE_NB] = { 0, 0, 2, 2, 3, 5, 0 };

inline int psqt_index(Color c, Square s) {
    // Table is laid out rank 8 -> rank 1, so flip_rank for WHITE
    return (c == WHITE) ? flip_rank(s) : s;
}

inline int scale_w(int val, int weight) {
    return (val * weight) / 100;
}

inline int taper(int mg, int eg, int phase) {
    return (mg * phase + eg * (24 - phase)) / 24;
}

} // namespace

EvalBreakdown eval::evaluate_detailed(const Board& board, PersonalityType ptype) {
    EvalBreakdown bd;
    const PersonalityConfig& pc = personality::get(ptype);

    int phase = board.game_phase();
    bd.phase = phase;

    // Specialized endgame shortcut
    Score special = 0;
    if (endgame::evaluate_specialized(board, special)) {
        bd.total = special;
        bd.material = board.material_balance(board.side());
        return bd;
    }

    int mat_mg[2] = {0, 0}, mat_eg[2] = {0, 0};
    int psq_mg[2] = {0, 0}, psq_eg[2] = {0, 0};
    int mob_mg[2] = {0, 0}, mob_eg[2] = {0, 0};
    int pawn_mg[2] = {0, 0}, pawn_eg[2] = {0, 0};
    int pass_mg[2] = {0, 0}, pass_eg[2] = {0, 0};
    int ksafe_mg[2] = {0, 0};
    int katt_mg[2] = {0, 0};
    int space_mg[2] = {0, 0};
    int center_mg[2] = {0, 0};
    int outpost_mg[2] = {0, 0}, outpost_eg[2] = {0, 0};
    int threat_mg[2] = {0, 0}, threat_eg[2] = {0, 0};
    int coord_mg[2] = {0, 0};

    Bitboard occ = board.occupied();
    Bitboard pawn_att[2] = {0, 0};
    Bitboard all_att[2] = {0, 0};
    Bitboard minor_att[2] = {0, 0};
    int atk_count[2] = {0, 0};
    int atk_units[2] = {0, 0};

    // Precompute pawn attacks for both colors
    for (int c = 0; c < 2; ++c) {
        Color col = Color(c);
        Bitboard pawns = board.pieces(col, PAWN);
        if (col == WHITE) pawn_att[c] = shift_bb<7>(pawns) | shift_bb<9>(pawns);
        else              pawn_att[c] = shift_bb<-7>(pawns) | shift_bb<-9>(pawns);
        all_att[c] |= pawn_att[c];
    }

    for (int c = 0; c < 2; ++c) {
        Color col = Color(c);
        Color them = ~col;
        Bitboard own_pawns = board.pieces(col, PAWN);
        Bitboard enemy_pawns = board.pieces(them, PAWN);
        Bitboard enemy_kzone = KingZoneBB[them][board.king_square(them)];
        Bitboard mob_area = ~board.pieces(col) & ~pawn_att[them];

        // Material + Bishop pair
        for (int pt = PAWN; pt <= QUEEN; ++pt) {
            int cnt = board.count(col, PieceType(pt));
            mat_mg[c] += cnt * PIECE_VALUE_MG[pt];
            mat_eg[c] += cnt * PIECE_VALUE_EG[pt];
        }
        if (board.count(col, BISHOP) >= 2) {
            mat_mg[c] += 36;
            mat_eg[c] += 52;
        }
        // Slight penalty for doubled knights / slight bonus for rook pair coordination
        if (board.count(col, ROOK) >= 2) {
            coord_mg[c] += 10;
        }

        // Pawns: PSQT, structure, passed pawns, center, space
        Bitboard pawns = own_pawns;
        while (pawns) {
            Square s = pop_lsb(pawns);
            int idx = psqt_index(col, s);
            int f = file_of(s);
            int r = rank_of(s);
            int rr = relative_rank(col, r);

            psq_mg[c] += PAWN_MG[idx];
            psq_eg[c] += PAWN_EG[idx];

            // Doubled pawn
            Bitboard same_file_ahead = file_bb(f) & ForwardRanksBB[col][r] & own_pawns;
            if (same_file_ahead) {
                pawn_mg[c] -= 12;
                pawn_eg[c] -= 18;
            }

            // Isolated pawn
            bool isolated = (AdjacentFilesBB[f] & own_pawns) == 0;
            if (isolated) {
                pawn_mg[c] -= 14;
                pawn_eg[c] -= 16;
            }

            // Connected / supported pawn
            if (pawn_attacks(them, s) & own_pawns) {
                pawn_mg[c] += 8;
                pawn_eg[c] += 6;
            }

            // Passed pawn
            if ((PassedPawnMask[col][s] & enemy_pawns) == 0) {
                int bmg = PASSED_BONUS_MG[rr];
                int beg = PASSED_BONUS_EG[rr];
                if (pawn_attacks(them, s) & own_pawns) { // protected passer
                    bmg = (bmg * 5) / 4;
                    beg = (beg * 5) / 4;
                }
                if (rr >= 4 && phase <= 10) {
                    int dist_own = SquareDistance[board.king_square(col)][s];
                    int dist_enemy = SquareDistance[board.king_square(them)][s];
                    beg += (dist_enemy - dist_own) * (rr * 3);
                }
                if (endgame::is_unstoppable_passer(board, col, s)) {
                    beg += 180;
                }
                pass_mg[c] += bmg;
                pass_eg[c] += beg;
            }

            // Space & center control
            if (square_bb(s) & CENTER_BB) {
                center_mg[c] += 14;
            } else if (square_bb(s) & EXTENDED_CENTER_BB) {
                center_mg[c] += 5;
            }
            if (rr >= 2 && rr <= 4 && f >= 2 && f <= 5) {
                space_mg[c] += 6;
            }
        }

        // Knights
        Bitboard knights = board.pieces(col, KNIGHT);
        while (knights) {
            Square s = pop_lsb(knights);
            int idx = psqt_index(col, s);
            psq_mg[c] += KNIGHT_MG[idx];
            psq_eg[c] += KNIGHT_EG[idx];

            Bitboard att = knight_attacks(s);
            all_att[c] |= att;
            minor_att[c] |= att;

            int mob = popcount(att & mob_area);
            mob_mg[c] += KNIGHT_MOB[std::min(mob, 8)];
            mob_eg[c] += KNIGHT_MOB[std::min(mob, 8)];

            if (att & enemy_kzone) {
                atk_count[c]++;
                atk_units[c] += KING_ATTACK_WEIGHT[KNIGHT] * popcount(att & enemy_kzone);
            }

            // Outpost check (ranks 4-6, no enemy pawns on adjacent files ahead, supported by own pawn)
            int rr = relative_rank(col, s);
            if (rr >= 3 && rr <= 5) {
                Bitboard enemy_ahead = AdjacentFilesBB[file_of(s)] & ForwardRanksBB[col][rank_of(s)] & enemy_pawns;
                if (!enemy_ahead) {
                    int bonus = (pawn_attacks(them, s) & own_pawns) ? 26 : 12;
                    outpost_mg[c] += bonus;
                    outpost_eg[c] += bonus / 2;
                }
            }
            if (att & CENTER_BB) center_mg[c] += 4;
        }

        // Bishops
        Bitboard bishops = board.pieces(col, BISHOP);
        while (bishops) {
            Square s = pop_lsb(bishops);
            int idx = psqt_index(col, s);
            psq_mg[c] += BISHOP_MG[idx];
            psq_eg[c] += BISHOP_EG[idx];

            Bitboard att = bishop_attacks(s, occ);
            all_att[c] |= att;
            minor_att[c] |= att;

            int mob = popcount(att & mob_area);
            mob_mg[c] += BISHOP_MOB[std::min(mob, 13)];
            mob_eg[c] += BISHOP_MOB[std::min(mob, 13)];

            if (att & enemy_kzone) {
                atk_count[c]++;
                atk_units[c] += KING_ATTACK_WEIGHT[BISHOP] * popcount(att & enemy_kzone);
            }
            if (att & CENTER_BB) center_mg[c] += 4;
        }

        // Rooks
        Bitboard rooks = board.pieces(col, ROOK);
        while (rooks) {
            Square s = pop_lsb(rooks);
            int idx = psqt_index(col, s);
            psq_mg[c] += ROOK_MG[idx];
            psq_eg[c] += ROOK_EG[idx];

            Bitboard att = rook_attacks(s, occ);
            all_att[c] |= att;

            int mob = popcount(att & mob_area);
            mob_mg[c] += ROOK_MOB[std::min(mob, 14)];
            mob_eg[c] += ROOK_MOB[std::min(mob, 14)] + (mob / 2);

            // Open / semi-open file
            Bitboard fbb = file_bb(s);
            if ((fbb & own_pawns) == 0) {
                if ((fbb & enemy_pawns) == 0) {
                    coord_mg[c] += 22; // open file
                    if (fbb & enemy_kzone) atk_units[c] += 3;
                } else {
                    coord_mg[c] += 12; // semi-open file
                    if (fbb & enemy_kzone) atk_units[c] += 2;
                }
            }

            // Rook on 7th rank
            if (relative_rank(col, s) == 6 &&
                (relative_rank(col, board.king_square(them)) == 7 || (rank_bb(s) & enemy_pawns))) {
                coord_mg[c] += 18;
                mob_eg[c] += 22;
            }

            if (att & enemy_kzone) {
                atk_count[c]++;
                atk_units[c] += KING_ATTACK_WEIGHT[ROOK] * popcount(att & enemy_kzone);
            }
            if (att & rooks) {
                coord_mg[c] += 8; // connected rooks
            }
        }

        // Queens
        Bitboard queens = board.pieces(col, QUEEN);
        while (queens) {
            Square s = pop_lsb(queens);
            int idx = psqt_index(col, s);
            psq_mg[c] += QUEEN_MG[idx];
            psq_eg[c] += QUEEN_EG[idx];

            Bitboard att = queen_attacks(s, occ);
            all_att[c] |= att;

            int mob = popcount(att & mob_area);
            mob_mg[c] += QUEEN_MOB[std::min(mob, 27)];
            mob_eg[c] += QUEEN_MOB[std::min(mob, 27)];

            if (att & enemy_kzone) {
                atk_count[c]++;
                atk_units[c] += KING_ATTACK_WEIGHT[QUEEN] * popcount(att & enemy_kzone);
            }
        }

        // King PSQT & Pawn Shield
        Square ksq = board.king_square(col);
        int kidx = psqt_index(col, ksq);
        psq_mg[c] += KING_MG[kidx];
        psq_eg[c] += scale_w(KING_EG[kidx], pc.endgame_king_weight);
        all_att[c] |= king_attacks(ksq);

        // Pawn shield on castled kingside/queenside
        int kf = file_of(ksq);
        int kr = rank_of(ksq);
        if (phase >= 8 && (kf <= 2 || kf >= 5) && relative_rank(col, kr) <= 1) {
            int f_start = std::max(0, kf - 1);
            int f_end = std::min(7, kf + 1);
            int shield = 0;
            for (int f = f_start; f <= f_end; ++f) {
                Bitboard fbb = file_bb(f);
                Bitboard our_p = fbb & own_pawns;
                if (our_p) {
                    Square ps = (col == WHITE) ? lsb(our_p) : Square(63 - __builtin_clzll(our_p));
                    int prr = relative_rank(col, ps);
                    if (prr == 1) shield += 18;
                    else if (prr == 2) shield += 10;
                    else shield += 3;
                } else {
                    // Open file near our king
                    shield -= ((fbb & enemy_pawns) == 0) ? 24 : 14;
                }
            }
            ksafe_mg[c] += shield;
        } else if (phase >= 14 && relative_rank(col, kr) >= 2) {
            // Uncastled / exposed king in middle
            ksafe_mg[c] -= 32;
        }
    }

    // Non-linear king attack danger scoring
    for (int c = 0; c < 2; ++c) {
        if (atk_count[c] >= 2) {
            int u = std::min(atk_units[c], 32);
            int danger = (u * u * (atk_count[c] + 1)) / 14;
            katt_mg[c] = std::min(danger, 420);
        } else if (atk_count[c] == 1 && atk_units[c] >= 4) {
            katt_mg[c] = atk_units[c] * 3;
        }
    }
    bd.white_attackers = atk_count[WHITE];
    bd.black_attackers = atk_count[BLACK];
    bd.white_king_danger = katt_mg[BLACK];
    bd.black_king_danger = katt_mg[WHITE];

    // Threats: enemy pieces attacked by pawns or minors, or hanging/undefended
    for (int c = 0; c < 2; ++c) {
        Color us = Color(c);
        Color them = ~us;

        // Pawn threats on non-pawns
        Bitboard p_threats = pawn_att[us] & (board.pieces(them) & ~board.pieces(them, PAWN) & ~board.pieces(them, KING));
        threat_mg[c] += popcount(p_threats) * 32;
        threat_eg[c] += popcount(p_threats) * 24;

        // Minor threats on rooks/queens
        Bitboard m_threats = minor_att[us] & (board.pieces(them, ROOK) | board.pieces(them, QUEEN));
        threat_mg[c] += popcount(m_threats) * 24;
        threat_eg[c] += popcount(m_threats) * 18;

        // Hanging/loose enemy pieces attacked by us and not defended by enemy
        Bitboard hanging = all_att[us] & ~all_att[them] & (board.pieces(them) & ~board.pieces(them, KING));
        while (hanging) {
            Square s = pop_lsb(hanging);
            PieceType pt = type_of(board.piece_on(s));
            int bonus = (pt == PAWN) ? 14 : (pt == KNIGHT || pt == BISHOP) ? 28 : (pt == ROOK) ? 38 : 50;
            threat_mg[c] += bonus;
            threat_eg[c] += (bonus * 3) / 4;
        }
    }

    // Side-to-move perspective helpers
    Color us = board.side();
    Color them = ~us;

    int d_mat_mg = mat_mg[us] - mat_mg[them];
    int d_mat_eg = mat_eg[us] - mat_eg[them];
    int d_psq_mg = psq_mg[us] - psq_mg[them];
    int d_psq_eg = psq_eg[us] - psq_eg[them];
    int d_mob_mg = mob_mg[us] - mob_mg[them];
    int d_mob_eg = mob_eg[us] - mob_eg[them];
    int d_pawn_mg = pawn_mg[us] - pawn_mg[them];
    int d_pawn_eg = pawn_eg[us] - pawn_eg[them];
    int d_pass_mg = pass_mg[us] - pass_mg[them];
    int d_pass_eg = pass_eg[us] - pass_eg[them];
    int d_ksafe_mg = ksafe_mg[us] - ksafe_mg[them];
    int d_katt_mg = katt_mg[us] - katt_mg[them];
    int d_space_mg = space_mg[us] - space_mg[them];
    int d_center_mg = center_mg[us] - center_mg[them];
    int d_outpost_mg = outpost_mg[us] - outpost_mg[them];
    int d_outpost_eg = outpost_eg[us] - outpost_eg[them];
    int d_threat_mg = threat_mg[us] - threat_mg[them];
    int d_threat_eg = threat_eg[us] - threat_eg[them];
    int d_coord_mg = coord_mg[us] - coord_mg[them];

    // Initiative & tempo
    int tempo = 12;
    int initiative_raw = 0;
    if (d_mob_mg > 15 && phase >= 10) initiative_raw += 10;
    if (d_katt_mg > 30) initiative_raw += 12;
    if (d_pass_eg > 40) initiative_raw += 8;

    // Apply personality weights
    int w_mat   = scale_w(taper(d_mat_mg, d_mat_eg, phase), pc.material_weight);
    int w_psq   = taper(d_psq_mg, d_psq_eg, phase);
    int w_mob   = scale_w(taper(d_mob_mg, d_mob_eg, phase), pc.mobility_weight);
    int w_pawn  = scale_w(taper(d_pawn_mg, d_pawn_eg, phase), pc.pawn_structure_weight);
    int w_pass  = scale_w(taper(d_pass_mg, d_pass_eg, phase), pc.passed_pawn_weight);
    int w_ksafe = scale_w(taper(d_ksafe_mg, 0, phase), pc.king_safety_weight);
    int w_katt  = scale_w(taper(d_katt_mg, 0, phase), pc.king_attack_weight);
    int w_space = scale_w(taper(d_space_mg, 0, phase), pc.space_weight);
    int w_cent  = scale_w(taper(d_center_mg, 0, phase), pc.center_weight);
    int w_outp  = scale_w(taper(d_outpost_mg, d_outpost_eg, phase), pc.outpost_weight);
    int w_thrt  = scale_w(taper(d_threat_mg, d_threat_eg, phase), pc.threat_weight);
    int w_coord = taper(d_coord_mg, d_coord_mg / 2, phase);
    int w_init  = scale_w(initiative_raw, pc.initiative_weight) + tempo;

    // Opposition bonus in pure pawn endgames
    int opp_bonus = 0;
    if (!board.has_non_pawn(WHITE) && !board.has_non_pawn(BLACK)) {
        opp_bonus = endgame::opposition_score(board);
    }

    int total = w_mat + w_psq + w_mob + w_pawn + w_pass + w_ksafe + w_katt +
                w_space + w_cent + w_outp + w_thrt + w_coord + w_init + opp_bonus;

    // Drawish endgame scaling
    if (phase <= 6 && total != 0) {
        Color stronger = total > 0 ? us : them;
        int sf = endgame::scale_factor(board, stronger);
        total = (total * sf) / 64;
    }

    bd.total = static_cast<Score>(total);
    bd.material = static_cast<Score>(taper(d_mat_mg, d_mat_eg, phase));
    bd.psqt = static_cast<Score>(w_psq);
    bd.mobility = static_cast<Score>(w_mob);
    bd.pawn_structure = static_cast<Score>(w_pawn);
    bd.passed_pawns = static_cast<Score>(w_pass);
    bd.king_safety = static_cast<Score>(w_ksafe);
    bd.king_attack = static_cast<Score>(w_katt);
    bd.space = static_cast<Score>(w_space);
    bd.center = static_cast<Score>(w_cent);
    bd.outposts = static_cast<Score>(w_outp);
    bd.threats = static_cast<Score>(w_thrt);
    bd.initiative = static_cast<Score>(w_init);
    bd.piece_coordination = static_cast<Score>(w_coord);
    bd.dynamic_comp = static_cast<Score>(w_mob + w_katt + w_init + w_coord + w_thrt);

    return bd;
}

namespace { bool g_use_nnue = false; }

void eval::set_use_nnue(bool enabled) { g_use_nnue = enabled; }
bool eval::using_nnue() { return g_use_nnue; }

Score eval::evaluate(const Board& board, PersonalityType ptype) {
    Score classical = evaluate_detailed(board, ptype).total;
    if (g_use_nnue && nnue::is_loaded()) {
        Score net = nnue::evaluate(board);
        return static_cast<Score>((classical * 7 + net * 3) / 10);
    }
    return classical;
}

} // namespace tactix
