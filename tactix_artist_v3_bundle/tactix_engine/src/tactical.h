#ifndef TACTIX_TACTICAL_H
#define TACTIX_TACTICAL_H

#include "board.h"
#include <string>
#include <vector>

namespace tactix {

struct TacticalReport {
    bool is_tricky = false;
    bool is_quiet_tactic = false;
    bool is_defensive_resource = false;
    bool gives_check = false;
    bool is_double_check = false;
    bool creates_fork = false;
    bool creates_discovered_attack = false;
    bool creates_pin = false;
    bool is_zwischenzug = false;
    bool is_unusual_retreat = false;
    bool creates_multiple_threats = false;
    bool attacks_enemy_king = false;
    bool exploits_overload = false;
    int trickiness_score = 0; // 0..100
    std::vector<std::string> motifs;
    std::string explanation;
};

namespace tactical {
    TacticalReport analyze_move(Board& board, Move m, Score eval_before, Score eval_after, bool is_best_move = false);
}

} // namespace tactix

#endif // TACTIX_TACTICAL_H
