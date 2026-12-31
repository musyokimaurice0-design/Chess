#ifndef TACTIX_ZOBRIST_H
#define TACTIX_ZOBRIST_H

#include "types.h"

namespace tactix {

namespace zobrist {
    extern Key psq[PIECE_NB][SQUARE_NB];
    extern Key enpassant[8];
    extern Key castling[16];
    extern Key side;
    extern Key pawn_key[PIECE_NB][SQUARE_NB];

    void init();
}

} // namespace tactix

#endif // TACTIX_ZOBRIST_H
