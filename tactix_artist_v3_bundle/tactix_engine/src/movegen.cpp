#include "movegen.h"
#include <sstream>

namespace tactix {

namespace {

inline void add_promotions(MoveList& list, Square from, Square to) {
    list.push_back(Move::make(from, to, PROMOTION, QUEEN));
    list.push_back(Move::make(from, to, PROMOTION, ROOK));
    list.push_back(Move::make(from, to, PROMOTION, BISHOP));
    list.push_back(Move::make(from, to, PROMOTION, KNIGHT));
}

template <Color Us, bool GenCaps, bool GenQuiets>
void generate_pawns(const Board& board, MoveList& list) {
    constexpr Color Them = ~Us;
    constexpr int PushDir = (Us == WHITE) ? 8 : -8;
    constexpr Bitboard PromoRank = (Us == WHITE) ? RANK_7_BB : RANK_2_BB;
    constexpr Bitboard Rank3 = (Us == WHITE) ? RANK_3_BB : RANK_6_BB;

    Bitboard pawns = board.pieces(Us, PAWN);
    Bitboard enemies = board.pieces(Them);
    Bitboard empty = ~board.occupied();

    Bitboard pawns_on_7 = pawns & PromoRank;
    Bitboard pawns_not_7 = pawns & ~PromoRank;

    // Pushes (non-promotion)
    if constexpr (GenQuiets) {
        Bitboard single_push = shift_bb<PushDir>(pawns_not_7) & empty;
        Bitboard double_push = shift_bb<PushDir>(single_push & Rank3) & empty;
        while (single_push) {
            Square to = pop_lsb(single_push);
            list.push_back(Move::make(Square(to - PushDir), to));
        }
        while (double_push) {
            Square to = pop_lsb(double_push);
            list.push_back(Move::make(Square(to - 2 * PushDir), to));
        }
    }

    // Promotions
    if (pawns_on_7) {
        Bitboard promo_push = shift_bb<PushDir>(pawns_on_7) & empty;
        while (promo_push) {
            Square to = pop_lsb(promo_push);
            if constexpr (GenCaps) {
                list.push_back(Move::make(Square(to - PushDir), to, PROMOTION, QUEEN));
                list.push_back(Move::make(Square(to - PushDir), to, PROMOTION, ROOK));
                list.push_back(Move::make(Square(to - PushDir), to, PROMOTION, BISHOP));
                list.push_back(Move::make(Square(to - PushDir), to, PROMOTION, KNIGHT));
            }
        }
        if constexpr (GenCaps) {
            constexpr int CapLeft  = (Us == WHITE) ? 7 : -9;
            constexpr int CapRight = (Us == WHITE) ? 9 : -7;
            Bitboard left_cap = shift_bb<CapLeft>(pawns_on_7) & enemies;
            Bitboard right_cap = shift_bb<CapRight>(pawns_on_7) & enemies;
            while (left_cap) {
                Square to = pop_lsb(left_cap);
                add_promotions(list, Square(to - CapLeft), to);
            }
            while (right_cap) {
                Square to = pop_lsb(right_cap);
                add_promotions(list, Square(to - CapRight), to);
            }
        }
    }

    // Normal captures & En passant
    if constexpr (GenCaps) {
        constexpr int CapLeft  = (Us == WHITE) ? 7 : -9;
        constexpr int CapRight = (Us == WHITE) ? 9 : -7;
        Bitboard left_cap = shift_bb<CapLeft>(pawns_not_7) & enemies;
        Bitboard right_cap = shift_bb<CapRight>(pawns_not_7) & enemies;
        while (left_cap) {
            Square to = pop_lsb(left_cap);
            list.push_back(Move::make(Square(to - CapLeft), to));
        }
        while (right_cap) {
            Square to = pop_lsb(right_cap);
            list.push_back(Move::make(Square(to - CapRight), to));
        }

        Square ep = board.ep_sq();
        if (ep != SQ_NONE) {
            Bitboard ep_pawns = pawn_attacks(Them, ep) & pawns_not_7;
            while (ep_pawns) {
                Square from = pop_lsb(ep_pawns);
                list.push_back(Move::make(from, ep, EN_PASSANT));
            }
        }
    }
}

template <Color Us, bool GenCaps, bool GenQuiets>
void generate_all_t(const Board& board, MoveList& list) {
    list.clear();
    constexpr Color Them = ~Us;
    Bitboard occ = board.occupied();
    Bitboard enemies = board.pieces(Them);
    Bitboard target = 0;
    if constexpr (GenCaps) target |= enemies;
    if constexpr (GenQuiets) target |= ~occ;

    generate_pawns<Us, GenCaps, GenQuiets>(board, list);

    // Knights
    Bitboard knights = board.pieces(Us, KNIGHT);
    while (knights) {
        Square from = pop_lsb(knights);
        Bitboard att = knight_attacks(from) & target;
        while (att) list.push_back(Move::make(from, pop_lsb(att)));
    }

    // Bishops
    Bitboard bishops = board.pieces(Us, BISHOP);
    while (bishops) {
        Square from = pop_lsb(bishops);
        Bitboard att = bishop_attacks(from, occ) & target;
        while (att) list.push_back(Move::make(from, pop_lsb(att)));
    }

    // Rooks
    Bitboard rooks = board.pieces(Us, ROOK);
    while (rooks) {
        Square from = pop_lsb(rooks);
        Bitboard att = rook_attacks(from, occ) & target;
        while (att) list.push_back(Move::make(from, pop_lsb(att)));
    }

    // Queens
    Bitboard queens = board.pieces(Us, QUEEN);
    while (queens) {
        Square from = pop_lsb(queens);
        Bitboard att = queen_attacks(from, occ) & target;
        while (att) list.push_back(Move::make(from, pop_lsb(att)));
    }

    // King
    Square ksq = board.king_square(Us);
    Bitboard katt = king_attacks(ksq) & target;
    while (katt) list.push_back(Move::make(ksq, pop_lsb(katt)));

    // Castling
    if constexpr (GenQuiets) {
        int cr = board.castling();
        if constexpr (Us == WHITE) {
            if ((cr & WHITE_OO) && !(occ & (square_bb(SQ_F1) | square_bb(SQ_G1)))) {
                if (!board.is_square_attacked(SQ_E1, BLACK) &&
                    !board.is_square_attacked(SQ_F1, BLACK) &&
                    !board.is_square_attacked(SQ_G1, BLACK)) {
                    list.push_back(Move::make(SQ_E1, SQ_G1, CASTLING));
                }
            }
            if ((cr & WHITE_OOO) && !(occ & (square_bb(SQ_B1) | square_bb(SQ_C1) | square_bb(SQ_D1)))) {
                if (!board.is_square_attacked(SQ_E1, BLACK) &&
                    !board.is_square_attacked(SQ_D1, BLACK) &&
                    !board.is_square_attacked(SQ_C1, BLACK)) {
                    list.push_back(Move::make(SQ_E1, SQ_C1, CASTLING));
                }
            }
        } else {
            if ((cr & BLACK_OO) && !(occ & (square_bb(SQ_F8) | square_bb(SQ_G8)))) {
                if (!board.is_square_attacked(SQ_E8, WHITE) &&
                    !board.is_square_attacked(SQ_F8, WHITE) &&
                    !board.is_square_attacked(SQ_G8, WHITE)) {
                    list.push_back(Move::make(SQ_E8, SQ_G8, CASTLING));
                }
            }
            if ((cr & BLACK_OOO) && !(occ & (square_bb(SQ_B8) | square_bb(SQ_C8) | square_bb(SQ_D8)))) {
                if (!board.is_square_attacked(SQ_E8, WHITE) &&
                    !board.is_square_attacked(SQ_D8, WHITE) &&
                    !board.is_square_attacked(SQ_C8, WHITE)) {
                    list.push_back(Move::make(SQ_E8, SQ_C8, CASTLING));
                }
            }
        }
    }
}

} // namespace

void movegen::generate_pseudo_legal(const Board& board, MoveList& list) {
    if (board.side() == WHITE) generate_all_t<WHITE, true, true>(board, list);
    else generate_all_t<BLACK, true, true>(board, list);
}

void movegen::generate_captures(const Board& board, MoveList& list) {
    if (board.side() == WHITE) generate_all_t<WHITE, true, false>(board, list);
    else generate_all_t<BLACK, true, false>(board, list);
}

void movegen::generate_quiets(const Board& board, MoveList& list) {
    if (board.side() == WHITE) generate_all_t<WHITE, false, true>(board, list);
    else generate_all_t<BLACK, false, true>(board, list);
}

void movegen::generate_legal(Board& board, MoveList& list) {
    MoveList pseudo;
    generate_pseudo_legal(board, pseudo);
    list.clear();
    UndoInfo u;
    for (int i = 0; i < pseudo.size(); ++i) {
        if (board.make_move(pseudo[i], u)) {
            list.push_back(pseudo[i]);
            board.unmake_move(pseudo[i], u);
        }
    }
}

uint64_t movegen::perft(Board& board, int depth) {
    if (depth <= 0) return 1ULL;
    MoveList moves;
    generate_pseudo_legal(board, moves);
    uint64_t nodes = 0;
    UndoInfo u;
    for (int i = 0; i < moves.size(); ++i) {
        if (board.make_move(moves[i], u)) {
            nodes += (depth == 1) ? 1ULL : perft(board, depth - 1);
            board.unmake_move(moves[i], u);
        }
    }
    return nodes;
}

uint64_t movegen::perft_divide(Board& board, int depth, std::string& out) {
    std::ostringstream ss;
    MoveList moves;
    generate_pseudo_legal(board, moves);
    uint64_t total = 0;
    UndoInfo u;
    for (int i = 0; i < moves.size(); ++i) {
        if (board.make_move(moves[i], u)) {
            uint64_t n = (depth <= 1) ? 1ULL : perft(board, depth - 1);
            board.unmake_move(moves[i], u);
            ss << moves[i].to_uci() << ": " << n << "\n";
            total += n;
        }
    }
    ss << "\nTotal nodes: " << total << "\n";
    out = ss.str();
    return total;
}

} // namespace tactix
