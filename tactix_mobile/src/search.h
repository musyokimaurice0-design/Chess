#ifndef TACTIX_SEARCH_H
#define TACTIX_SEARCH_H

#include "board.h"
#include "transposition.h"
#include "personality.h"
#include "sacrifice.h"
#include "tactical.h"
#include <atomic>
#include <chrono>
#include <vector>
#include <functional>
#include <string>

namespace tactix {

struct SearchLimits {
    int max_depth = 64;
    int64_t movetime_ms = 0;   // 0 = calculate from clock or unlimited
    int64_t wtime_ms = 0;
    int64_t btime_ms = 0;
    int64_t winc_ms = 0;
    int64_t binc_ms = 0;
    int movestogo = 0;
    uint64_t max_nodes = 0;
    int multipv = 1;           // 1, 2, 3, 4, 5, 8, 10
    bool infinite = false;
    bool ponder = false;
};

struct SearchOptions {
    PersonalityType personality = PersonalityType::UNIVERSAL;
    int hash_mb = 64;
    int threads = 1;
    int move_overhead_ms = 20;
    int sacrifice_sensitivity = 50; // 0..100
    bool tactical_search = true;
    int max_depth_limit = 64;
    bool analysis_mode = false;

    // Tactix Artist 3.0 — creative move selection inside real games
    bool artist_mode = true;
    int creativity_window = 45;        // max cp below #1 boring move to allow a sound creative move
    int sacrifice_hunger = 80;         // 0..100
    bool prefer_underpromotions = true;
    bool sharp_openings = true;
    bool quiet_brilliance = true;
    bool log_creative_moves = true;
};

struct PVLine {
    int rank = 1;
    Move move = MOVE_NONE;
    std::string san;
    Score score = 0;
    int depth = 0;
    int seldepth = 0;
    uint64_t nodes = 0;
    uint64_t nps = 0;
    int64_t time_ms = 0;
    std::vector<Move> pv;
    int material_balance = 0;
    TacticalReport tactical;
    SacrificeAnalysis sacrifice;
};

struct SearchResult {
    Move best_move = MOVE_NONE;
    Move ponder_move = MOVE_NONE;
    Score best_score = 0;
    int depth = 0;
    int seldepth = 0;
    uint64_t nodes = 0;
    uint64_t nps = 0;
    int64_t time_ms = 0;
    std::vector<PVLine> pvs;

    // Dashboard comparison categories
    int best_objective_idx = -1;
    int best_attacking_idx = -1;
    int best_sacrifice_idx = -1;
    int best_tricky_idx = -1;
    bool has_sound_sacrifice = false;
    std::string artist_note;
};

using InfoCallback = std::function<void(const std::string&)>;

class SearchEngine {
public:
    SearchEngine();

    void set_options(const SearchOptions& opts);
    SearchOptions& options() { return opts; }
    const SearchOptions& options() const { return opts; }

    void resize_hash(int mb) { opts.hash_mb = mb; tt.resize(static_cast<size_t>(mb)); }
    void clear_hash() { tt.clear(); }
    void new_game();

    void stop() { stop_flag.store(true, std::memory_order_relaxed); }
    void reset_stop() { stop_flag.store(false, std::memory_order_relaxed); }

    SearchResult search(Board& board, const SearchLimits& limits, InfoCallback on_info = nullptr);

    // Format a full human-readable UCI info line
    static std::string format_uci_info(const PVLine& line, int hashfull);

    // Export full analysis as JSON for the Sacrifice Analysis Dashboard
    static std::string export_analysis_json(const Board& board, const SearchResult& res, PersonalityType ptype);

private:
    TranspositionTable tt;
    SearchOptions opts;
    std::atomic<bool> stop_flag{false};

    // Per-search state
    uint64_t nodes = 0;
    int seldepth = 0;
    std::chrono::steady_clock::time_point start_time;
    int64_t time_limit_ms = 0;
    uint64_t node_limit = 0;

    Move killers[MAX_PLY][2];
    int history[COLOR_NB][SQUARE_NB][SQUARE_NB];
    Move pv_table[MAX_PLY][MAX_PLY];
    int pv_length[MAX_PLY];

    static int lmr_table[MAX_PLY][MAX_MOVES];
    static void init_lmr();

    bool check_stop();
    int64_t elapsed_ms() const;
    int64_t compute_time_limit(const Board& board, const SearchLimits& limits) const;

    void score_moves(const Board& board, const MoveList& moves, int scores[], Move tt_move, int ply);
    Move pick_move(MoveList& moves, int scores[], int start_idx);

    Score qsearch(Board& board, Score alpha, Score beta, int ply);
    Score alphabeta(Board& board, int depth, Score alpha, Score beta, int ply, bool cutnode, const std::vector<Move>* excluded = nullptr);

    void clear_heuristics();
    void update_history(Color c, Move m, int bonus);
    void update_killers(Move m, int ply);
};

} // namespace tactix

#endif // TACTIX_SEARCH_H
