#include "endgame.h"
#include <cstdlib>
#include <algorithm>

namespace tactix {

namespace {
    int center_distance(Square s) {
        int f = file_of(s);
        int r = rank_of(s);
        int fd = std::max(3 - f, f - 4);
        int rd = std::max(3 - r, r - 4);
        return fd + rd; // 0 in center, 6 in corner
    }

    int corner_distance(Square s, bool dark_corner) {
        // Light corners: a8 (0,7), h1 (7,0)
        // Dark corners:  a1 (0,0), h8 (7,7)
        int f = file_of(s);
        int r = rank_of(s);
        if (dark_corner) {
            return std::min(f + r, (7 - f) + (7 - r));
        } else {
            return std::min(f + (7 - r), (7 - f) + r);
        }
    }
}

Score endgame::mop_up_score(Square win_king, Square lose_king, bool prefer_corner_color, bool dark_bishop_corner) {
    Score score = 0;
    if (prefer_corner_color) {
        score += (14 - corner_distance(lose_king, dark_bishop_corner)) * 18;
    } else {
        score += center_distance(lose_king) * 14;
    }
    int dist = SquareDistance[win_king][lose_king];
    score += (14 - dist) * 6;
    return score;
}

bool endgame::is_unstoppable_passer(const Board& board, Color c, Square pawn_sq) {
    Color them = ~c;
    // Must have no non-pawn enemy pieces
    if (board.has_non_pawn(them)) return false;

    int rr = relative_rank(c, pawn_sq);
    Square promo_sq = make_square(file_of(pawn_sq), c == WHITE ? 7 : 0);
    int steps = 7 - rr;
    if (rr == 1) steps--; // pawn can double push from 2nd rank

    int enemy_king_dist = SquareDistance[board.king_square(them)][promo_sq];
    int stm_bonus = (board.side() == c) ? 1 : 0;

    return (steps < enemy_king_dist + stm_bonus);
}

Score endgame::opposition_score(const Board& board) {
    Square wk = board.king_square(WHITE);
    Square bk = board.king_square(BLACK);
    int df = std::abs(file_of(wk) - file_of(bk));
    int dr = std::abs(rank_of(wk) - rank_of(bk));
    // Direct opposition (distance 2 orthogonally)
    if ((df == 0 && dr == 2) || (dr == 0 && df == 2)) {
        // Side NOT to move holds the opposition
        return -25;
    }
    // Diagonal opposition
    if (df == 2 && dr == 2) {
        return -12;
    }
    return 0;
}

bool endgame::evaluate_specialized(const Board& board, Score& score) {
    int wp = board.count(WHITE, PAWN);
    int bp = board.count(BLACK, PAWN);
    int wn = board.count(WHITE, KNIGHT), wb = board.count(WHITE, BISHOP);
    int wr = board.count(WHITE, ROOK),   wq = board.count(WHITE, QUEEN);
    int bn = board.count(BLACK, KNIGHT), bb = board.count(BLACK, BISHOP);
    int br = board.count(BLACK, ROOK),   bq = board.count(BLACK, QUEEN);

    int w_non_pawn = wn + wb + wr + wq;
    int b_non_pawn = bn + bb + br + bq;

    // No pawns on board: check basic mating endgames
    if (wp == 0 && bp == 0) {
        if (w_non_pawn == 0 && b_non_pawn == 0) {
            score = 0;
            return true;
        }
        // K vs K+minor draw
        if ((w_non_pawn == 1 && (wn + wb == 1) && b_non_pawn == 0) ||
            (b_non_pawn == 1 && (bn + bb == 1) && w_non_pawn == 0)) {
            score = 0;
            return true;
        }
        // K+NN vs K is theoretically a draw (cannot force mate)
        if ((wn == 2 && wb + wr + wq == 0 && b_non_pawn == 0) ||
            (bn == 2 && bb + br + bq == 0 && w_non_pawn == 0)) {
            score = 0;
            return true;
        }
        // KQK / KRK / KBBK / KBNK
        if (b_non_pawn == 0 && w_non_pawn > 0) {
            Score base = board.material_balance(WHITE);
            bool kbn = (wb == 1 && wn == 1 && wr == 0 && wq == 0);
            bool dark = (board.pieces(WHITE, BISHOP) & DARK_SQUARES_BB) != 0;
            Score s = base + 200 + mop_up_score(board.king_square(WHITE), board.king_square(BLACK), kbn, dark);
            score = (board.side() == WHITE) ? s : -s;
            return true;
        }
        if (w_non_pawn == 0 && b_non_pawn > 0) {
            Score base = board.material_balance(BLACK);
            bool kbn = (bb == 1 && bn == 1 && br == 0 && bq == 0);
            bool dark = (board.pieces(BLACK, BISHOP) & DARK_SQUARES_BB) != 0;
            Score s = base + 200 + mop_up_score(board.king_square(BLACK), board.king_square(WHITE), kbn, dark);
            score = (board.side() == BLACK) ? s : -s;
            return true;
        }
    }

    // KPK opposition evaluation when only kings + pawns remain
    if (w_non_pawn == 0 && b_non_pawn == 0 && (wp + bp) <= 2) {
        score = 0;
        // Let normal eval score the pawns, just add opposition bonus if close
        return false;
    }

    return false;
}

int endgame::scale_factor(const Board& board, Color stronger) {
    Color weaker = ~stronger;
    int sp = board.count(stronger, PAWN);
    int sb = board.count(stronger, BISHOP);
    int sn = board.count(stronger, KNIGHT);
    int sr = board.count(stronger, ROOK);
    int sq = board.count(stronger, QUEEN);

    int wb = board.count(weaker, BISHOP);
    int wn = board.count(weaker, KNIGHT);
    int wr = board.count(weaker, ROOK);
    int wq = board.count(weaker, QUEEN);

    // Opposite-colored bishops endgame scaling
    if (sb == 1 && wb == 1 && sn == 0 && wn == 0 && sr == 0 && wr == 0 && sq == 0 && wq == 0) {
        bool s_dark = (board.pieces(stronger, BISHOP) & DARK_SQUARES_BB) != 0;
        bool w_dark = (board.pieces(weaker, BISHOP) & DARK_SQUARES_BB) != 0;
        if (s_dark != w_dark) {
            if (sp <= 1) return 16;
            if (sp == 2) return 28;
            return 38;
        }
    }

    // No pawns for stronger side & small material advantage
    if (sp == 0) {
        int diff = board.material_balance(stronger);
        if (diff <= 350) return 12;
        if (diff <= 500 && (sr == 1 && (wb == 1 || wn == 1))) return 24;
    }

    return 64; // Normal full scale
}

} // namespace tactix
