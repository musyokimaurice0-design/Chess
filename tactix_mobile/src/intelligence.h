#ifndef TACTIX_INTELLIGENCE_H
#define TACTIX_INTELLIGENCE_H

#include "board.h"
#include "search.h"
#include <string>
#include <vector>

namespace tactix {

// Module 16: Granular feature toggles + global switch
struct IntelligenceConfig {
    bool enabled = true;
    bool quiet_move_search = true;
    bool zwischenzug_detection = true;
    bool sacrifice_intelligence = true;
    bool counter_sacrifice_analysis = true;
    bool brilliance_detection = true;
    bool practical_difficulty = true;
    bool trap_detection = true;
    bool fortress_detection = true;
    bool prophylactic_search = true;
    bool initiative_tracking = true;
    bool adaptive_opponent = false;
};

// Module 17: Analysis intensity levels
enum class AnalysisIntensity : int {
    LOW = 0,
    MEDIUM = 1,
    HIGH = 2,
    EXTREME = 3
};

// Module 12: Adaptive opponent modes & profile
enum class OpponentMode : int {
    PURE_STRENGTH = 0,
    PRACTICAL_EXPLOITATION = 1,
    ADAPTIVE_PERSONALITY = 2
};

struct OpponentProfile {
    int games_observed = 0;
    int tactical_oversights = 0;
    int king_safety_issues = 0;
    int passive_defenses = 0;
    int premature_exchanges = 0;
    int endgame_errors = 0;
    int missed_zwischenzugs = 0;
    int imbalance_errors = 0;
    OpponentMode mode = OpponentMode::PURE_STRENGTH;

    void reset() {
        games_observed = tactical_oversights = king_safety_issues = 0;
        passive_defenses = premature_exchanges = endgame_errors = 0;
        missed_zwischenzugs = imbalance_errors = 0;
    }
    std::string summary() const;
};

// Module 5: Attack Momentum classification
enum class AttackMomentumClass : int {
    NONE = 0,
    EXHAUSTED,
    SUPERFICIAL,
    PROMISING,
    GENUINE_DANGEROUS
};

struct AttackMomentumReport {
    AttackMomentumClass level = AttackMomentumClass::NONE;
    int score = 0;              // 0..100
    int active_attackers = 0;
    int available_checks = 0;
    int escape_squares = 0;
    std::string label;
    std::string justification;
};

// Module 6: Contextual Material Imbalance Intelligence
struct MaterialImbalanceReport {
    int adjustment_cp = 0;      // contextual adjustment from side-to-move perspective
    std::string pattern;        // e.g. "Exchange (R vs minor)", "Two bishops vs rook", etc.
    std::string explanation;
};

// Module 8: Fortress Detector
struct FortressReport {
    bool is_fortress_candidate = false;
    int draw_tendency = 0;      // 0..100
    std::vector<std::string> indicators;
    std::string summary;
};

// Module 10: Initiative Tracker
struct InitiativeReport {
    Color holder = WHITE;
    int intensity = 0;          // 0..100
    std::string persistence;    // "Temporary", "Moderate", "Sustainable"
    std::string justification;
};

// Module 4: Counter-Sacrifice Intelligence
struct CounterSacrificeReport {
    bool opponent_offered_material = false;
    bool safe_to_accept = true;
    std::string recommendation; // "Accept safely", "Decline / counterplay", "Counter-sacrifice candidate"
    std::string reason;
};

// Module 7: Trap Architect
struct TrapReport {
    bool is_trap_candidate = false;
    bool is_sound = true;
    std::string move_san;
    std::string best_defense_san;
    Score eval_best_defense = 0;
    std::string justification;
    std::string blunder_consequence;
};

// Module 13: Brilliance Index 2.0
struct BrillianceReport {
    int index = 0;              // 0..100
    std::string category;       // Exceptional, Highly creative, Interesting & difficult, Unusual, Ordinary
    bool objectively_sound = true;
    std::string rationale;
};

// Module 1-2, 9, 11, 13: Per-candidate enriched intelligence
struct CandidateIntelligence {
    int pv_index = 0;
    Move move = MOVE_NONE;
    std::string san;
    Score score = 0;
    int depth = 0;
    std::string pv_uci;
    std::string best_reply_san;
    int material_balance = 0;
    bool is_quiet_discovery = false;
    bool is_zwischenzug = false;
    bool is_prophylactic = false;
    int quiet_score = 0;        // 0..100
    int prophylaxis_score = 0;  // 0..100
    int practical_difficulty = 0; // 0..100
    std::vector<std::string> motifs;
    std::string positional_justification;
    BrillianceReport brilliance;
    TrapReport trap;
    SacrificeAnalysis sacrifice;
};

// Module 14 & 15: Full Chess Intelligence Lab output from Specialist Analysis Architecture
struct IntelligenceLabReport {
    std::string fen;
    std::string personality;
    std::string intensity;
    int depth = 0;
    int seldepth = 0;
    uint64_t nodes = 0;
    uint64_t nps = 0;
    int64_t time_ms = 0;

    Score objective_eval = 0;
    int practical_difficulty = 0; // 0..100 separate from objective eval

    AttackMomentumReport attack_momentum;
    MaterialImbalanceReport material_imbalance;
    FortressReport fortress;
    InitiativeReport initiative;
    CounterSacrificeReport counter_sacrifice;

    // 6 Lab Specialist Categories (A–F)
    int best_objective_idx = -1;
    int best_attacking_idx = -1;
    int best_sacrifice_idx = -1;
    int best_quiet_idx = -1;
    int best_tricky_idx = -1;
    int best_defensive_idx = -1;

    std::string decision_note;
    std::vector<CandidateIntelligence> candidates;
};

namespace intelligence {
    std::string intensity_to_string(AnalysisIntensity i);
    AnalysisIntensity intensity_from_string(const std::string& s);
    std::string opponent_mode_to_string(OpponentMode m);
    OpponentMode opponent_mode_from_string(const std::string& s);

    // Individual module evaluators
    int evaluate_practical_difficulty(Board& board, const SearchResult& sr);
    AttackMomentumReport evaluate_attack_momentum(Board& board, Color attacker);
    MaterialImbalanceReport evaluate_material_imbalance(const Board& board);
    FortressReport detect_fortress(const Board& board);
    InitiativeReport track_initiative(Board& board, const SearchResult& sr);
    CounterSacrificeReport analyze_counter_sacrifice(Board& board, const SearchResult& sr);
    int evaluate_prophylaxis(Board& board, Move m);
    bool detect_zwischenzug(Board& board, Move m, Score eval_before, Score eval_after);
    bool detect_quiet_discovery(Board& board, Move m, Score eval_before, Score eval_after, int& quiet_score, std::string& reason);
    std::vector<std::string> detect_extended_motifs(Board& board, Move m, Score eval_before, Score eval_after);
    TrapReport analyze_trap(Board& board, const PVLine& pv_line, Score best_score);
    BrillianceReport compute_brilliance_index(
        Board& board,
        const PVLine& line,
        Score best_score,
        Score second_best_score,
        int practical_difficulty,
        const std::vector<std::string>& motifs,
        bool is_quiet_discovery,
        bool is_zwischenzug
    );

    // Module 15: Full Specialist Analysis + Decision & Validation Layer
    IntelligenceLabReport run_intelligence_lab(
        Board& board,
        SearchEngine& engine,
        int depth,
        int multipv,
        const IntelligenceConfig& cfg,
        AnalysisIntensity intensity,
        const OpponentProfile& opp
    );

    std::string export_lab_json(const IntelligenceLabReport& report);
}

} // namespace tactix

#endif // TACTIX_INTELLIGENCE_H
