#ifndef TACTIX_BITBOARD_H
#define TACTIX_BITBOARD_H

#include "types.h"

namespace tactix {

constexpr Bitboard FILE_A_BB = 0x0101010101010101ULL;
constexpr Bitboard FILE_B_BB = FILE_A_BB << 1;
constexpr Bitboard FILE_C_BB = FILE_A_BB << 2;
constexpr Bitboard FILE_D_BB = FILE_A_BB << 3;
constexpr Bitboard FILE_E_BB = FILE_A_BB << 4;
constexpr Bitboard FILE_F_BB = FILE_A_BB << 5;
constexpr Bitboard FILE_G_BB = FILE_A_BB << 6;
constexpr Bitboard FILE_H_BB = FILE_A_BB << 7;

constexpr Bitboard RANK_1_BB = 0xFFULL;
constexpr Bitboard RANK_2_BB = RANK_1_BB << 8;
constexpr Bitboard RANK_3_BB = RANK_1_BB << 16;
constexpr Bitboard RANK_4_BB = RANK_1_BB << 24;
constexpr Bitboard RANK_5_BB = RANK_1_BB << 32;
constexpr Bitboard RANK_6_BB = RANK_1_BB << 40;
constexpr Bitboard RANK_7_BB = RANK_1_BB << 48;
constexpr Bitboard RANK_8_BB = RANK_1_BB << 56;

constexpr Bitboard DARK_SQUARES_BB  = 0xAA55AA55AA55AA55ULL;
constexpr Bitboard LIGHT_SQUARES_BB = ~DARK_SQUARES_BB;

constexpr Bitboard CENTER_BB = (FILE_D_BB | FILE_E_BB) & (RANK_4_BB | RANK_5_BB);
constexpr Bitboard EXTENDED_CENTER_BB = (FILE_C_BB | FILE_D_BB | FILE_E_BB | FILE_F_BB) & (RANK_3_BB | RANK_4_BB | RANK_5_BB | RANK_6_BB);

constexpr Bitboard square_bb(Square s) { return 1ULL << s; }
constexpr Bitboard file_bb(int f) { return FILE_A_BB << f; }
constexpr Bitboard file_bb(Square s) { return FILE_A_BB << file_of(s); }
constexpr Bitboard rank_bb(int r) { return RANK_1_BB << (r * 8); }
constexpr Bitboard rank_bb(Square s) { return RANK_1_BB << (rank_of(s) * 8); }

inline int popcount(Bitboard b) {
    return __builtin_popcountll(b);
}

inline Square lsb(Bitboard b) {
    return Square(__builtin_ctzll(b));
}

inline Square pop_lsb(Bitboard& b) {
    Square s = lsb(b);
    b &= b - 1;
    return s;
}

inline bool more_than_one(Bitboard b) {
    return (b & (b - 1)) != 0;
}

template <int Shift>
constexpr Bitboard shift_bb(Bitboard b) {
    if constexpr (Shift == 8)       return b << 8;
    else if constexpr (Shift == -8) return b >> 8;
    else if constexpr (Shift == 1)  return (b & ~FILE_H_BB) << 1;
    else if constexpr (Shift == -1) return (b & ~FILE_A_BB) >> 1;
    else if constexpr (Shift == 9)  return (b & ~FILE_H_BB) << 9;
    else if constexpr (Shift == 7)  return (b & ~FILE_A_BB) << 7;
    else if constexpr (Shift == -7) return (b & ~FILE_H_BB) >> 7;
    else if constexpr (Shift == -9) return (b & ~FILE_A_BB) >> 9;
    else return 0;
}

// Precomputed lookup tables
extern Bitboard PawnAttacks[COLOR_NB][SQUARE_NB];
extern Bitboard KnightAttacks[SQUARE_NB];
extern Bitboard KingAttacks[SQUARE_NB];
extern Bitboard BetweenBB[SQUARE_NB][SQUARE_NB];
extern Bitboard LineBB[SQUARE_NB][SQUARE_NB];
extern Bitboard PassedPawnMask[COLOR_NB][SQUARE_NB];
extern Bitboard AdjacentFilesBB[8];
extern Bitboard ForwardRanksBB[COLOR_NB][8];
extern Bitboard KingZoneBB[COLOR_NB][SQUARE_NB];
extern int SquareDistance[SQUARE_NB][SQUARE_NB];

// Magic bitboard structure for sliding pieces
struct Magic {
    Bitboard mask;
    Bitboard magic;
    Bitboard* attacks;
    unsigned shift;

    unsigned index(Bitboard occupied) const {
        return static_cast<unsigned>(((occupied & mask) * magic) >> shift);
    }
};

extern Magic RookMagics[SQUARE_NB];
extern Magic BishopMagics[SQUARE_NB];

namespace bitboards {
    void init();
}

inline Bitboard pawn_attacks(Color c, Square s) {
    return PawnAttacks[c][s];
}

inline Bitboard knight_attacks(Square s) {
    return KnightAttacks[s];
}

inline Bitboard king_attacks(Square s) {
    return KingAttacks[s];
}

inline Bitboard bishop_attacks(Square s, Bitboard occupied) {
    return BishopMagics[s].attacks[BishopMagics[s].index(occupied)];
}

inline Bitboard rook_attacks(Square s, Bitboard occupied) {
    return RookMagics[s].attacks[RookMagics[s].index(occupied)];
}

inline Bitboard queen_attacks(Square s, Bitboard occupied) {
    return bishop_attacks(s, occupied) | rook_attacks(s, occupied);
}

inline Bitboard attacks_bb(PieceType pt, Square s, Bitboard occupied) {
    switch (pt) {
        case KNIGHT: return knight_attacks(s);
        case BISHOP: return bishop_attacks(s, occupied);
        case ROOK:   return rook_attacks(s, occupied);
        case QUEEN:  return queen_attacks(s, occupied);
        case KING:   return king_attacks(s);
        default:     return 0;
    }
}

inline Bitboard between_bb(Square s1, Square s2) { return BetweenBB[s1][s2]; }
inline Bitboard line_bb(Square s1, Square s2) { return LineBB[s1][s2]; }

inline bool aligned(Square s1, Square s2, Square s3) {
    return (LineBB[s1][s2] & square_bb(s3)) != 0;
}

} // namespace tactix

#endif // TACTIX_BITBOARD_H
