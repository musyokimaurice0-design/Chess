#include "zobrist.h"

namespace tactix {

namespace zobrist {

Key psq[PIECE_NB][SQUARE_NB];
Key enpassant[8];
Key castling[16];
Key side;
Key pawn_key[PIECE_NB][SQUARE_NB];

namespace {
    uint64_t splitmix64(uint64_t& x) {
        uint64_t z = (x += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
}

void init() {
    static bool initialized = false;
    if (initialized) return;
    initialized = true;

    uint64_t seed = 0x5441435449583236ULL; // "TACTIX26"
    for (int p = 0; p < PIECE_NB; ++p) {
        for (int s = 0; s < SQUARE_NB; ++s) {
            psq[p][s] = splitmix64(seed);
            pawn_key[p][s] = (type_of(Piece(p)) == PAWN) ? psq[p][s] : 0ULL;
        }
    }
    for (int f = 0; f < 8; ++f) {
        enpassant[f] = splitmix64(seed);
    }
    for (int c = 0; c < 16; ++c) {
        castling[c] = splitmix64(seed);
    }
    side = splitmix64(seed);
}

} // namespace zobrist

} // namespace tactix
