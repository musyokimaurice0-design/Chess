#ifndef TACTIX_ENDGAME_H
#define TACTIX_ENDGAME_H

#include "board.h"

namespace tactix {

namespace endgame {
    // Returns true and writes exact/scaled score (from side-to-move perspective)
    // for specialized theoretical endgames (KQK, KRK, KBBK, KBNK, KPK, etc.)
    bool evaluate_specialized(const Board& board, Score& score);

    // Drawish scaling factor (0..64, where 64 = normal, 32 = half, 0 = draw)
    int scale_factor(const Board& board, Color stronger);

    // Bonus for driving enemy king to edge/corner and closing distance between kings
    Score mop_up_score(Square win_king, Square lose_king, bool prefer_corner_color, bool dark_bishop_corner);

    // Check if a pawn is unstoppable by the enemy king (rule of the square)
    bool is_unstoppable_passer(const Board& board, Color c, Square pawn_sq);

    // Opposition bonus for K+P endgames
    Score opposition_score(const Board& board);
}

} // namespace tactix

#endif // TACTIX_ENDGAME_H
