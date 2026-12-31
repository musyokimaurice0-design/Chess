#ifndef TACTIX_PERSONALITY_H
#define TACTIX_PERSONALITY_H

#include <string>

namespace tactix {

enum class PersonalityType : int {
    UNIVERSAL = 0,
    AGGRESSIVE_ATTACKER = 1,
    BRILLIANT_SACRIFICER = 2,
    TACTICAL_TRICKSTER = 3,
    POSITIONAL_MASTER = 4,
    DEFENSIVE_GENIUS = 5,
    CHAOS_MODE = 6,
    ENDGAME_SPECIALIST = 7,
    COUNT = 8
};

struct PersonalityConfig {
    PersonalityType type = PersonalityType::UNIVERSAL;
    std::string name;
    std::string description;

    // Evaluation multipliers (100 = neutral baseline)
    int material_weight       = 100;
    int mobility_weight       = 100;
    int king_attack_weight    = 100;
    int king_safety_weight    = 100;
    int pawn_structure_weight = 100;
    int space_weight          = 100;
    int center_weight         = 100;
    int outpost_weight        = 100;
    int initiative_weight     = 100;
    int passed_pawn_weight    = 100;
    int endgame_king_weight   = 100;
    int threat_weight         = 100;

    // Sacrifice & tactical personality parameters
    int sacrifice_sensitivity = 50;   // 0..100: how eagerly to explore sacrifice candidates
    int sacrifice_bonus_cap   = 0;    // max centipawn tie-break bias for validated sacrifices
    int complexity_bonus      = 0;    // slight bias toward dynamic/complicated positions
    int trickiness_bonus      = 0;    // slight bias toward tricky/multi-threat moves
    int contempt              = 0;    // centipawn contempt against draws
    int max_blunder_tolerance = 80;   // reject sacrifices losing more than this (unless mode overrides)
    bool validate_sacrifices  = true; // always run validation pipeline
};

namespace personality {
    const PersonalityConfig& get(PersonalityType type);
    PersonalityType from_string(const std::string& name);
    std::string to_string(PersonalityType type);
    std::string list_names();
}

} // namespace tactix

#endif // TACTIX_PERSONALITY_H
