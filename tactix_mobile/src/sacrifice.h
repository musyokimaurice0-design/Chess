#ifndef TACTIX_SACRIFICE_H
#define TACTIX_SACRIFICE_H

#include "board.h"
#include "personality.h"
#include <string>
#include <vector>

namespace tactix {

enum class SacrificeClass : int {
    NONE = 0,
    BRILLIANT,
    SOUND,
    SPECULATIVE,
    DUBIOUS,
    BLUNDER,
    TEMPORARY,
    EXCHANGE
};

struct SacrificeAnalysis {
    bool is_sacrifice = false;
    Move move = MOVE_NONE;
    std::string san;
    std::string sacrificed_piece;
    int material_given_up = 0;     // centipawns
    int material_recovered = 0;    // centipawns
    int net_material_change = 0;   // negative means material deficit along PV
    Score eval_before = 0;
    Score eval_after = 0;
    Score eval_best_alt = 0;
    std::string best_opponent_reply_san;
    std::string attack_continuation; // PV string
    int king_attack_score = 0;
    int positional_comp_score = 0;
    int tactical_comp_score = 0;
    std::string compensation_summary;
    std::string tactical_justification;
    SacrificeClass classification = SacrificeClass::NONE;
    int confidence_pct = 0; // 0..100
};

namespace sacrifice {
    std::string class_to_string(SacrificeClass sc);

    // Detect whether a move gives up material immediately (negative SEE or moving to an attacked square for free)
    bool is_candidate_sacrifice(const Board& board, Move m, int& est_given_up, PieceType& sac_pt);

    // Full classification pipeline driven strictly by search results & PV material balance
    SacrificeAnalysis validate_and_classify(
        Board& board,
        Move m,
        const std::vector<Move>& pv,
        Score eval_before,
        Score eval_after,
        Score eval_best_alt,
        int search_depth,
        PersonalityType ptype
    );
}

} // namespace tactix

#endif // TACTIX_SACRIFICE_H
