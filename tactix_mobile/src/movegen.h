#ifndef TACTIX_MOVEGEN_H
#define TACTIX_MOVEGEN_H

#include "board.h"

namespace tactix {

namespace movegen {
    void generate_pseudo_legal(const Board& board, MoveList& list);
    void generate_captures(const Board& board, MoveList& list);
    void generate_quiets(const Board& board, MoveList& list);
    void generate_legal(Board& board, MoveList& list);
    uint64_t perft(Board& board, int depth);
    uint64_t perft_divide(Board& board, int depth, std::string& out);
}

} // namespace tactix

#endif // TACTIX_MOVEGEN_H
