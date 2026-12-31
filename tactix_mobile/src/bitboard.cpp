#include "bitboard.h"
#include <cstring>
#include <vector>

namespace tactix {

Bitboard PawnAttacks[COLOR_NB][SQUARE_NB];
Bitboard KnightAttacks[SQUARE_NB];
Bitboard KingAttacks[SQUARE_NB];
Bitboard BetweenBB[SQUARE_NB][SQUARE_NB];
Bitboard LineBB[SQUARE_NB][SQUARE_NB];
Bitboard PassedPawnMask[COLOR_NB][SQUARE_NB];
Bitboard AdjacentFilesBB[8];
Bitboard ForwardRanksBB[COLOR_NB][8];
Bitboard KingZoneBB[COLOR_NB][SQUARE_NB];
int SquareDistance[SQUARE_NB][SQUARE_NB];

Magic RookMagics[SQUARE_NB];
Magic BishopMagics[SQUARE_NB];

namespace {

Bitboard RookTable[0x19000];
Bitboard BishopTable[0x1480];

struct PRNG {
    uint64_t s;
    explicit PRNG(uint64_t seed) : s(seed) {}
    uint64_t rand64() {
        s ^= s >> 12;
        s ^= s << 25;
        s ^= s >> 27;
        return s * 2685821657736338717ULL;
    }
    uint64_t sparse_rand64() {
        return rand64() & rand64() & rand64();
    }
};

Bitboard sliding_attack(const int dirs[][2], int num_dirs, Square sq, Bitboard occupied) {
    Bitboard attacks = 0;
    int sr = rank_of(sq);
    int sf = file_of(sq);
    for (int d = 0; d < num_dirs; ++d) {
        int r = sr + dirs[d][0];
        int f = sf + dirs[d][1];
        while (r >= 0 && r < 8 && f >= 0 && f < 8) {
            Bitboard sqb = square_bb(make_square(f, r));
            attacks |= sqb;
            if (occupied & sqb) break;
            r += dirs[d][0];
            f += dirs[d][1];
        }
    }
    return attacks;
}

constexpr int RookDirs[4][2]   = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
constexpr int BishopDirs[4][2] = { {1, 1}, {1, -1}, {-1, 1}, {-1, -1} };

void init_magics(Magic magics[], Bitboard table[], bool is_rook) {
    int size = 0;
    Bitboard occupancy[4096];
    Bitboard reference[4096];
    int epoch[4096] = {};
    int cnt = 0;

    PRNG rng(is_rook ? 0x10703B2A8F91D2E5ULL : 0xA8F123C4D5E6F709ULL);

    for (int s = 0; s < 64; ++s) {
        Square sq = Square(s);
        Bitboard edges = ((RANK_1_BB | RANK_8_BB) & ~rank_bb(sq)) |
                         ((FILE_A_BB | FILE_H_BB) & ~file_bb(sq));

        Magic& m = magics[sq];
        m.mask = sliding_attack(is_rook ? RookDirs : BishopDirs, 4, sq, 0) & ~edges;
        m.shift = 64 - popcount(m.mask);
        m.attacks = (sq == SQ_A1) ? table : magics[sq - 1].attacks + size;

        Bitboard b = 0;
        size = 0;
        do {
            occupancy[size] = b;
            reference[size] = sliding_attack(is_rook ? RookDirs : BishopDirs, 4, sq, b);
            size++;
            b = (b - m.mask) & m.mask;
        } while (b);

        for (int i = 0; i < size; ) {
            for (m.magic = 0; popcount((m.magic * m.mask) >> 56) < 6; ) {
                m.magic = rng.sparse_rand64();
            }
            for (++cnt, i = 0; i < size; ++i) {
                unsigned idx = m.index(occupancy[i]);
                if (epoch[idx] < cnt) {
                    epoch[idx] = cnt;
                    m.attacks[idx] = reference[i];
                } else if (m.attacks[idx] != reference[i]) {
                    break;
                }
            }
        }
    }
}

} // namespace

void bitboards::init() {
    static bool initialized = false;
    if (initialized) return;
    initialized = true;

    // Distances
    for (int s1 = 0; s1 < 64; ++s1) {
        for (int s2 = 0; s2 < 64; ++s2) {
            int df = std::abs(file_of(Square(s1)) - file_of(Square(s2)));
            int dr = std::abs(rank_of(Square(s1)) - rank_of(Square(s2)));
            SquareDistance[s1][s2] = std::max(df, dr);
        }
    }

    // Adjacent files
    for (int f = 0; f < 8; ++f) {
        Bitboard bb = 0;
        if (f > 0) bb |= file_bb(f - 1);
        if (f < 7) bb |= file_bb(f + 1);
        AdjacentFilesBB[f] = bb;
    }

    // Forward ranks
    for (int r = 0; r < 8; ++r) {
        Bitboard w = 0, b = 0;
        for (int rr = r + 1; rr < 8; ++rr) w |= rank_bb(rr);
        for (int rr = r - 1; rr >= 0; --rr) b |= rank_bb(rr);
        ForwardRanksBB[WHITE][r] = w;
        ForwardRanksBB[BLACK][r] = b;
    }

    // Leaper attacks
    for (int s = 0; s < 64; ++s) {
        Square sq = Square(s);
        Bitboard b = square_bb(sq);

        PawnAttacks[WHITE][s] = shift_bb<7>(b) | shift_bb<9>(b);
        PawnAttacks[BLACK][s] = shift_bb<-7>(b) | shift_bb<-9>(b);

        Bitboard k = 0;
        constexpr int kd[8][2] = { {2,1},{2,-1},{-2,1},{-2,-1},{1,2},{1,-2},{-1,2},{-1,-2} };
        for (auto& d : kd) {
            int r = rank_of(sq) + d[0];
            int f = file_of(sq) + d[1];
            if (r >= 0 && r < 8 && f >= 0 && f < 8) k |= square_bb(make_square(f, r));
        }
        KnightAttacks[s] = k;

        Bitboard kg = 0;
        for (int dr = -1; dr <= 1; ++dr) {
            for (int df = -1; df <= 1; ++df) {
                if (dr == 0 && df == 0) continue;
                int r = rank_of(sq) + dr;
                int f = file_of(sq) + df;
                if (r >= 0 && r < 8 && f >= 0 && f < 8) kg |= square_bb(make_square(f, r));
            }
        }
        KingAttacks[s] = kg;

        // Passed pawn masks
        Bitboard files = file_bb(sq) | AdjacentFilesBB[file_of(sq)];
        PassedPawnMask[WHITE][s] = files & ForwardRanksBB[WHITE][rank_of(sq)];
        PassedPawnMask[BLACK][s] = files & ForwardRanksBB[BLACK][rank_of(sq)];

        // King zones (king ring + 1 rank forward toward enemy)
        KingZoneBB[WHITE][s] = kg | b | shift_bb<8>(kg | b);
        KingZoneBB[BLACK][s] = kg | b | shift_bb<-8>(kg | b);
    }

    // Magic bitboards
    init_magics(RookMagics, RookTable, true);
    init_magics(BishopMagics, BishopTable, false);

    // LineBB and BetweenBB
    std::memset(LineBB, 0, sizeof(LineBB));
    std::memset(BetweenBB, 0, sizeof(BetweenBB));

    for (int s1 = 0; s1 < 64; ++s1) {
        Square sq1 = Square(s1);
        for (int s2 = 0; s2 < 64; ++s2) {
            if (s1 == s2) continue;
            Square sq2 = Square(s2);
            if (bishop_attacks(sq1, 0) & square_bb(sq2)) {
                LineBB[s1][s2] = (bishop_attacks(sq1, 0) & bishop_attacks(sq2, 0)) | square_bb(sq1) | square_bb(sq2);
                BetweenBB[s1][s2] = bishop_attacks(sq1, square_bb(sq2)) & bishop_attacks(sq2, square_bb(sq1));
            } else if (rook_attacks(sq1, 0) & square_bb(sq2)) {
                LineBB[s1][s2] = (rook_attacks(sq1, 0) & rook_attacks(sq2, 0)) | square_bb(sq1) | square_bb(sq2);
                BetweenBB[s1][s2] = rook_attacks(sq1, square_bb(sq2)) & rook_attacks(sq2, square_bb(sq1));
            }
        }
    }
}

} // namespace tactix
