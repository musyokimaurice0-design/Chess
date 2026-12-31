#ifndef TACTIX_WEIGHTS_H
#define TACTIX_WEIGHTS_H

#include "types.h"
#include "personality.h"
#include <cstdint>
#include <string>

namespace tactix {

// Portable binary weights file (.txw) — analogous to a compact parameter file
// for Tactix's classical evaluation, material imbalances, sacrifice, and personality weights.
struct TactixWeights {
    char magic[4] = { 'T', 'X', 'W', '1' };
    uint32_t version = 1;
    uint32_t reserved = 0;

    // Tapered piece values
    int32_t piece_mg[PIECE_TYPE_NB] = { 0, 100, 325, 340, 500, 975, 20000 };
    int32_t piece_eg[PIECE_TYPE_NB] = { 0, 100, 315, 330, 510, 960, 20000 };

    // Imbalance & structural bonuses
    int32_t bishop_pair_mg = 36;
    int32_t bishop_pair_eg = 52;
    int32_t rook_pair_mg = 10;
    int32_t knight_pair_penalty = 8;
    int32_t exchange_bonus_active = 28;
    int32_t passed_pawn_scale = 100;
    int32_t king_attack_scale = 100;
    int32_t mobility_scale = 100;
    int32_t initiative_scale = 100;
    int32_t sacrifice_sensitivity_default = 50;

    // Personality bias vector (8 personalities)
    int32_t personality_sac_cap[8] = { 0, 18, 28, 14, 0, 0, 22, 0 };
    int32_t personality_tricky_bonus[8] = { 0, 8, 10, 24, 0, 8, 20, 0 };
    int32_t personality_contempt[8] = { 0, 25, 20, 15, 5, -20, 30, 10 };

    uint64_t checksum = 0;
};

namespace weights {
    TactixWeights& current();
    uint64_t compute_checksum(const TactixWeights& w);
    bool save_to_file(const std::string& path, const TactixWeights& w, std::string& err);
    bool load_from_file(const std::string& path, TactixWeights& out, std::string& err);
}

} // namespace tactix

#endif // TACTIX_WEIGHTS_H
