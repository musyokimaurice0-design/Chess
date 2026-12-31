#ifndef TACTIX_EVALUATE_H
#define TACTIX_EVALUATE_H

#include "board.h"
#include "personality.h"

namespace tactix {

struct EvalBreakdown {
    Score total = 0;          // Final score from side-to-move perspective
    Score material = 0;       // From side-to-move perspective
    Score psqt = 0;
    Score mobility = 0;
    Score pawn_structure = 0;
    Score passed_pawns = 0;
    Score king_safety = 0;
    Score king_attack = 0;
    Score space = 0;
    Score center = 0;
    Score outposts = 0;
    Score threats = 0;
    Score initiative = 0;
    Score piece_coordination = 0;
    Score dynamic_comp = 0;
    int phase = 0;            // 0..24
    int white_attackers = 0;
    int black_attackers = 0;
    int white_king_danger = 0;
    int black_king_danger = 0;
};

namespace eval {
    Score evaluate(const Board& board, PersonalityType ptype = PersonalityType::UNIVERSAL);
    EvalBreakdown evaluate_detailed(const Board& board, PersonalityType ptype = PersonalityType::UNIVERSAL);
    void set_use_nnue(bool enabled);
    bool using_nnue();
}

} // namespace tactix

#endif // TACTIX_EVALUATE_H
