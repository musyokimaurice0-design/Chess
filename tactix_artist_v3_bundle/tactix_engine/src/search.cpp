#include "search.h"
#include "evaluate.h"
#include "movegen.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>
#include <iomanip>

namespace tactix {

int SearchEngine::lmr_table[MAX_PLY][MAX_MOVES];

void SearchEngine::init_lmr() {
    static bool initialized = false;
    if (initialized) return;
    initialized = true;
    for (int d = 0; d < MAX_PLY; ++d) {
        for (int m = 0; m < MAX_MOVES; ++m) {
            if (d == 0 || m == 0) {
                lmr_table[d][m] = 0;
            } else {
                lmr_table[d][m] = static_cast<int>(0.75 + std::log(d) * std::log(m) / 2.25);
            }
        }
    }
}

SearchEngine::SearchEngine() : tt(64) {
    init_lmr();
    clear_heuristics();
}

void SearchEngine::set_options(const SearchOptions& o) {
    bool hash_changed = (o.hash_mb != opts.hash_mb);
    opts = o;
    if (hash_changed) tt.resize(static_cast<size_t>(std::max(1, opts.hash_mb)));
}

void SearchEngine::new_game() {
    tt.clear();
    clear_heuristics();
}

void SearchEngine::clear_heuristics() {
    std::memset(killers, 0, sizeof(killers));
    std::memset(history, 0, sizeof(history));
    std::memset(pv_table, 0, sizeof(pv_table));
    std::memset(pv_length, 0, sizeof(pv_length));
}

int64_t SearchEngine::elapsed_ms() const {
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now - start_time).count();
}

bool SearchEngine::check_stop() {
    if (stop_flag.load(std::memory_order_relaxed)) return true;
    if (node_limit > 0 && nodes >= node_limit) {
        stop_flag.store(true, std::memory_order_relaxed);
        return true;
    }
    if ((nodes & 2047ULL) == 0 && time_limit_ms > 0) {
        if (elapsed_ms() >= time_limit_ms) {
            stop_flag.store(true, std::memory_order_relaxed);
            return true;
        }
    }
    return false;
}

int64_t SearchEngine::compute_time_limit(const Board& board, const SearchLimits& limits) const {
    if (limits.infinite) return 0;
    if (limits.movetime_ms > 0) {
        return std::max<int64_t>(10, limits.movetime_ms - opts.move_overhead_ms);
    }
    int64_t time = (board.side() == WHITE) ? limits.wtime_ms : limits.btime_ms;
    int64_t inc  = (board.side() == WHITE) ? limits.winc_ms  : limits.binc_ms;
    if (time <= 0) return 0;

    int mtg = (limits.movestogo > 0) ? limits.movestogo : 30;
    int64_t alloc = (time / mtg) + (inc * 3) / 4 - opts.move_overhead_ms;
    int64_t max_cap = (time / 3) - opts.move_overhead_ms;
    alloc = std::min(alloc, max_cap);
    return std::max<int64_t>(10, alloc);
}

void SearchEngine::update_history(Color c, Move m, int bonus) {
    int& h = history[c][m.from()][m.to()];
    int clamped = std::clamp(bonus, -400, 400);
    h += clamped - (h * std::abs(clamped)) / 16384;
}

void SearchEngine::update_killers(Move m, int ply) {
    if (ply >= MAX_PLY) return;
    if (killers[ply][0] != m) {
        killers[ply][1] = killers[ply][0];
        killers[ply][0] = m;
    }
}

void SearchEngine::score_moves(const Board& board, const MoveList& moves, int scores[], Move tt_move, int ply) {
    Color us = board.side();
    for (int i = 0; i < moves.size(); ++i) {
        Move m = moves[i];
        if (m == tt_move) {
            scores[i] = 10000000;
            continue;
        }
        if (board.is_capture(m)) {
            Piece vic = board.captured_piece(m);
            Piece att = board.piece_on(m.from());
            int mvv_lva = PIECE_VALUE_SIMPLE[type_of(vic)] * 16 - PIECE_VALUE_SIMPLE[type_of(att)];
            int see_val = board.see(m);
            if (see_val >= 0) {
                scores[i] = 2000000 + see_val * 16 + mvv_lva;
            } else {
                // Keep losing captures lower, though sacrifice-sensitive modes still search them well
                scores[i] = 100000 + mvv_lva;
            }
            if (m.type() == PROMOTION) scores[i] += PIECE_VALUE_SIMPLE[m.promotion_type()] * 10;
            continue;
        }
        if (m.type() == PROMOTION) {
            scores[i] = 1900000 + PIECE_VALUE_SIMPLE[m.promotion_type()] * 10;
            continue;
        }
        if (ply < MAX_PLY) {
            if (m == killers[ply][0]) {
                scores[i] = 900000;
                continue;
            }
            if (m == killers[ply][1]) {
                scores[i] = 800000;
                continue;
            }
        }
        scores[i] = history[us][m.from()][m.to()];
    }
}

Move SearchEngine::pick_move(MoveList& moves, int scores[], int start_idx) {
    int best_idx = start_idx;
    int best_score = scores[start_idx];
    for (int i = start_idx + 1; i < moves.size(); ++i) {
        if (scores[i] > best_score) {
            best_score = scores[i];
            best_idx = i;
        }
    }
    if (best_idx != start_idx) {
        std::swap(moves[start_idx], moves[best_idx]);
        std::swap(scores[start_idx], scores[best_idx]);
    }
    return moves[start_idx];
}

Score SearchEngine::qsearch(Board& board, Score alpha, Score beta, int ply) {
    nodes++;
    if (ply > seldepth) seldepth = ply;
    if (ply >= MAX_PLY - 1) return eval::evaluate(board, opts.personality);

    if (check_stop()) return 0;

    if (board.is_draw(ply)) return 0;

    bool in_chk = board.in_check();
    Score stand_pat = -SCORE_INFINITE;

    if (!in_chk) {
        stand_pat = eval::evaluate(board, opts.personality);
        if (stand_pat >= beta) return beta;
        if (stand_pat > alpha) alpha = stand_pat;
    }

    MoveList moves;
    if (in_chk) movegen::generate_pseudo_legal(board, moves);
    else        movegen::generate_captures(board, moves);

    int scores[MAX_MOVES];
    score_moves(board, moves, scores, MOVE_NONE, ply);

    int legal_moves = 0;
    UndoInfo u;
    for (int i = 0; i < moves.size(); ++i) {
        Move m = pick_move(moves, scores, i);

        // Delta pruning & SEE pruning when not in check
        if (!in_chk) {
            if (m.type() != PROMOTION) {
                Piece vic = board.captured_piece(m);
                Score delta = PIECE_VALUE_MG[type_of(vic)] + 200;
                if (stand_pat + delta < alpha) continue;
                if (board.see(m) < 0) continue;
            }
        }

        if (!board.make_move(m, u)) continue;
        legal_moves++;

        Score score = -qsearch(board, -beta, -alpha, ply + 1);
        board.unmake_move(m, u);

        if (stop_flag.load(std::memory_order_relaxed)) return 0;

        if (score >= beta) return beta;
        if (score > alpha) alpha = score;
    }

    if (in_chk && legal_moves == 0) {
        return -SCORE_MATE + ply;
    }

    return alpha;
}

Score SearchEngine::alphabeta(Board& board, int depth, Score alpha, Score beta, int ply, bool cutnode, const std::vector<Move>* excluded) {
    if (ply < MAX_PLY) pv_length[ply] = ply;
    if (ply > seldepth) seldepth = ply;

    bool is_root = (ply == 0);
    bool is_pv = (beta - alpha > 1);

    if (!is_root && check_stop()) return 0;

    if (!is_root) {
        if (board.is_draw(ply)) {
            const auto& pc = personality::get(opts.personality);
            return -pc.contempt;
        }
        // Mate distance pruning
        alpha = std::max(alpha, -SCORE_MATE + ply);
        beta  = std::min(beta, SCORE_MATE - ply - 1);
        if (alpha >= beta) return alpha;
    }

    bool in_chk = board.in_check();
    // Check extension
    if (in_chk && ply < MAX_PLY - 4) depth++;

    if (depth <= 0) return qsearch(board, alpha, beta, ply);

    nodes++;

    if (ply >= MAX_PLY - 1) return eval::evaluate(board, opts.personality);

    // Transposition Table probe (skip when root excludes moves for Multi-PV)
    TTEntry tte;
    bool tt_hit = false;
    Move tt_move = MOVE_NONE;
    if (!excluded || excluded->empty()) {
        tt_hit = tt.probe(board.key(), tte);
        if (tt_hit) {
            tt_move = tte.move();
            if (!is_pv && !is_root && tte.depth >= depth) {
                Score tt_score = TranspositionTable::score_from_tt(tte.score, ply);
                TTFlag flag = tte.flag();
                if (flag == TT_EXACT) return tt_score;
                if (flag == TT_LOWER && tt_score >= beta) return tt_score;
                if (flag == TT_UPPER && tt_score <= alpha) return tt_score;
            }
        }
    }

    Score static_eval = in_chk ? -SCORE_INFINITE : eval::evaluate(board, opts.personality);

    // Reverse Futility Pruning (static null move pruning)
    if (!is_pv && !in_chk && depth <= 3 && std::abs(beta) < SCORE_MATE_IN_MAX_PLY) {
        Score margin = 95 * depth;
        if (static_eval - margin >= beta) return static_eval;
    }

    // Null-Move Pruning
    if (!is_pv && !in_chk && depth >= 3 && cutnode &&
        board.has_non_pawn(board.side()) &&
        static_eval >= beta &&
        std::abs(beta) < SCORE_MATE_IN_MAX_PLY) {
        int R = 2 + (depth >= 6 ? 1 : 0) + std::min((static_eval - beta) / 220, 2);
        UndoInfo null_u;
        board.make_null_move(null_u);
        Score null_score = -alphabeta(board, depth - 1 - R, -beta, -beta + 1, ply + 1, false);
        board.unmake_null_move(null_u);

        if (stop_flag.load(std::memory_order_relaxed)) return 0;
        if (null_score >= beta) {
            if (null_score >= SCORE_MATE_IN_MAX_PLY) null_score = beta;
            return null_score;
        }
    }

    MoveList moves;
    movegen::generate_pseudo_legal(board, moves);
    int scores[MAX_MOVES];
    score_moves(board, moves, scores, tt_move, ply);

    Score orig_alpha = alpha;
    Move best_move = MOVE_NONE;
    Score best_score = -SCORE_INFINITE;
    int legal_moves = 0;
    Move quiets_searched[MAX_MOVES];
    int quiet_count = 0;

    UndoInfo u;
    for (int i = 0; i < moves.size(); ++i) {
        Move m = pick_move(moves, scores, i);

        // Skip excluded root moves for Multi-PV
        if (is_root && excluded && !excluded->empty()) {
            bool skip = false;
            for (Move ex : *excluded) {
                if (m == ex) { skip = true; break; }
            }
            if (skip) continue;
        }

        bool is_cap = board.is_capture(m);
        bool is_promo = (m.type() == PROMOTION);
        bool is_quiet = !is_cap && !is_promo;

        // Check legality
        if (!board.make_move(m, u)) continue;
        legal_moves++;

        bool gives_chk = board.in_check();

        // Late Move Pruning (LMP) for quiet moves at low depth
        if (!is_pv && !in_chk && !gives_chk && is_quiet && depth <= 3 && legal_moves > (5 + depth * depth * 2)) {
            board.unmake_move(m, u);
            continue;
        }

        int extension = 0;
        // Tactical check extension handled inside child call when in_chk; avoid double-extending

        Score score;
        if (legal_moves == 1) {
            score = -alphabeta(board, depth - 1 + extension, -beta, -alpha, ply + 1, false);
        } else {
            // Late Move Reductions (LMR)
            int R = 0;
            if (depth >= 3 && legal_moves >= 4 && is_quiet && !in_chk && !gives_chk) {
                R = lmr_table[std::min(depth, MAX_PLY - 1)][std::min(legal_moves, MAX_MOVES - 1)];
                if (is_pv) R = std::max(0, R - 1);
                if (m == killers[ply][0] || m == killers[ply][1]) R = std::max(0, R - 1);
                R = std::clamp(R, 0, depth - 2);
            }

            // Principal Variation Search (zero window)
            score = -alphabeta(board, depth - 1 - R + extension, -alpha - 1, -alpha, ply + 1, true);

            // Re-search if LMR failed high
            if (score > alpha && R > 0) {
                score = -alphabeta(board, depth - 1 + extension, -alpha - 1, -alpha, ply + 1, !cutnode);
            }
            // Full window re-search if PVS failed high inside PV node
            if (score > alpha && score < beta) {
                score = -alphabeta(board, depth - 1 + extension, -beta, -alpha, ply + 1, false);
            }
        }

        board.unmake_move(m, u);

        if (stop_flag.load(std::memory_order_relaxed)) return 0;

        if (is_quiet && quiet_count < MAX_MOVES) quiets_searched[quiet_count++] = m;

        if (score > best_score) {
            best_score = score;
            best_move = m;

            if (score > alpha) {
                alpha = score;
                if (ply < MAX_PLY) {
                    pv_table[ply][ply] = m;
                    for (int j = ply + 1; j < pv_length[ply + 1]; ++j) {
                        pv_table[ply][j] = pv_table[ply + 1][j];
                    }
                    pv_length[ply] = pv_length[ply + 1];
                }

                if (alpha >= beta) {
                    if (is_quiet) {
                        update_killers(m, ply);
                        int bonus = depth * depth;
                        update_history(board.side(), m, bonus);
                        for (int q = 0; q < quiet_count - 1; ++q) {
                            update_history(board.side(), quiets_searched[q], -bonus / 2);
                        }
                    }
                    break;
                }
            }
        }
    }

    if (legal_moves == 0) {
        return in_chk ? (-SCORE_MATE + ply) : 0;
    }

    // Store in TT (skip excluded Multi-PV root searches)
    if (!excluded || excluded->empty()) {
        TTFlag flag = TT_EXACT;
        if (best_score <= orig_alpha) flag = TT_UPPER;
        else if (best_score >= beta)  flag = TT_LOWER;
        tt.store(board.key(), best_score, best_move, depth, flag, ply);
    }

    return best_score;
}

SearchResult SearchEngine::search(Board& board, const SearchLimits& limits, InfoCallback on_info) {
    SearchResult res;
    stop_flag.store(false, std::memory_order_relaxed);
    start_time = std::chrono::steady_clock::now();
    nodes = 0;
    seldepth = 0;
    time_limit_ms = compute_time_limit(board, limits);
    node_limit = limits.max_nodes;
    tt.new_search();

    MoveList root_legal;
    movegen::generate_legal(board, root_legal);
    if (root_legal.empty()) {
        res.best_move = MOVE_NONE;
        res.best_score = board.in_check() ? -SCORE_MATE : 0;
        return res;
    }

    int target_depth = std::clamp(std::min(limits.max_depth, opts.max_depth_limit), 1, MAX_PLY - 4);
    int gui_pv = std::clamp(limits.multipv, 1, std::min(10, root_legal.size()));
    int internal_pv = opts.artist_mode ? std::max(gui_pv, std::min(4, root_legal.size())) : gui_pv;
    int requested_pv = internal_pv;

    // Decay history between searches
    for (int c = 0; c < 2; ++c)
        for (int f = 0; f < 64; ++f)
            for (int t = 0; t < 64; ++t)
                history[c][f][t] /= 2;

    Score static_root_eval = eval::evaluate(board, opts.personality);
    std::vector<PVLine> last_complete_pvs;
    Score prev_best_score = 0;

    for (int depth = 1; depth <= target_depth; ++depth) {
        std::vector<Move> excluded;
        std::vector<PVLine> cur_pvs;

        for (int pv_idx = 0; pv_idx < requested_pv; ++pv_idx) {
            Score alpha = -SCORE_INFINITE;
            Score beta  =  SCORE_INFINITE;

            // Aspiration windows on PV 1 starting from depth 4
            if (pv_idx == 0 && depth >= 4 && std::abs(prev_best_score) < SCORE_MATE_IN_MAX_PLY) {
                Score window = 45;
                alpha = std::max(-SCORE_INFINITE, prev_best_score - window);
                beta  = std::min( SCORE_INFINITE, prev_best_score + window);
            }

            Score score = 0;
            while (true) {
                score = alphabeta(board, depth, alpha, beta, 0, false, excluded.empty() ? nullptr : &excluded);
                if (stop_flag.load(std::memory_order_relaxed)) break;

                if (score <= alpha) {
                    alpha = std::max(-SCORE_INFINITE, alpha - 120);
                    beta  = std::min( SCORE_INFINITE, beta + 60);
                    if (alpha < -1500) alpha = -SCORE_INFINITE;
                } else if (score >= beta) {
                    beta  = std::min( SCORE_INFINITE, beta + 120);
                    alpha = std::max(-SCORE_INFINITE, alpha - 60);
                    if (beta > 1500) beta = SCORE_INFINITE;
                } else {
                    break;
                }
            }

            if (stop_flag.load(std::memory_order_relaxed)) break;

            if (pv_length[0] == 0) break;
            Move best_m = pv_table[0][0];
            excluded.push_back(best_m);

            PVLine line;
            line.rank = pv_idx + 1;
            line.move = best_m;
            line.san = board.move_to_san(best_m);
            line.score = score;
            line.depth = depth;
            line.seldepth = seldepth;
            line.nodes = nodes;
            line.time_ms = std::max<int64_t>(1, elapsed_ms());
            line.nps = (nodes * 1000ULL) / static_cast<uint64_t>(line.time_ms);
            line.material_balance = board.material_balance(board.side());
            for (int k = 0; k < pv_length[0]; ++k) line.pv.push_back(pv_table[0][k]);

            cur_pvs.push_back(line);
        }

        if (stop_flag.load(std::memory_order_relaxed)) {
            if (!last_complete_pvs.empty()) break;
            if (!cur_pvs.empty()) last_complete_pvs = cur_pvs;
            break;
        }

        if (!cur_pvs.empty()) {
            // Sort PVs by score descending
            std::sort(cur_pvs.begin(), cur_pvs.end(), [](const PVLine& a, const PVLine& b) {
                return a.score > b.score;
            });
            for (size_t i = 0; i < cur_pvs.size(); ++i) cur_pvs[i].rank = static_cast<int>(i + 1);

            last_complete_pvs = cur_pvs;
            prev_best_score = cur_pvs[0].score;
            res.depth = depth;
            res.seldepth = seldepth;

            if (on_info) {
                int hf = tt.hashfull();
                int emit_n = std::min(gui_pv, static_cast<int>(last_complete_pvs.size()));
                for (int ei = 0; ei < emit_n; ++ei) {
                    on_info(format_uci_info(last_complete_pvs[ei], hf));
                }
            }
        }

        // Early exit if forced mate found and no time wasted (only single-PV)
        if (requested_pv == 1 && depth >= 4 && is_mate_score(prev_best_score) && time_limit_ms > 0) {
            if (elapsed_ms() > time_limit_ms / 4) break;
        }

        if (time_limit_ms > 0 && elapsed_ms() >= time_limit_ms) break;
    }

    // Fallback if stopped before depth 1 finished
    if (last_complete_pvs.empty()) {
        PVLine fallback;
        fallback.rank = 1;
        fallback.move = root_legal[0];
        fallback.san = board.move_to_san(root_legal[0]);
        fallback.score = static_root_eval;
        fallback.depth = 1;
        fallback.seldepth = seldepth;
        fallback.nodes = nodes;
        fallback.time_ms = std::max<int64_t>(1, elapsed_ms());
        fallback.nps = (nodes * 1000ULL) / static_cast<uint64_t>(fallback.time_ms);
        fallback.pv.push_back(root_legal[0]);
        fallback.material_balance = board.material_balance(board.side());
        last_complete_pvs.push_back(fallback);
    }

    // Run Sacrifice Validation Pipeline & Tricky Move Detector across all PVs
    Score best_alt_score = last_complete_pvs.size() > 1 ? last_complete_pvs[1].score : last_complete_pvs[0].score;
    Score best_non_sac_score = -SCORE_INFINITE;
    for (const auto& line : last_complete_pvs) {
        int est = 0; PieceType spt = NO_PIECE_TYPE;
        if (!sacrifice::is_candidate_sacrifice(board, line.move, est, spt)) {
            if (line.score > best_non_sac_score) best_non_sac_score = line.score;
        }
    }
    if (best_non_sac_score == -SCORE_INFINITE) best_non_sac_score = best_alt_score;

    const PersonalityConfig& pc = personality::get(opts.personality);
    int best_obj = 0, best_atk = -1, best_sac = -1, best_tricky = -1;
    int max_atk_score = -1;
    int max_sac_rank = -1;
    int max_tricky_score = -1;

    for (size_t i = 0; i < last_complete_pvs.size(); ++i) {
        PVLine& line = last_complete_pvs[i];
        Score cmp_alt = (i == 0) ? best_non_sac_score : last_complete_pvs[0].score;
        line.tactical = tactical::analyze_move(board, line.move, static_root_eval, line.score, i == 0);
        line.sacrifice = sacrifice::validate_and_classify(
            board, line.move, line.pv, static_root_eval, line.score, cmp_alt, line.depth, opts.personality
        );

        // Best attacking move
        int atk_val = (line.tactical.attacks_enemy_king ? 40 : 0) +
                      (line.tactical.gives_check ? 25 : 0) +
                      line.sacrifice.king_attack_score / 4 +
                      (line.score >= last_complete_pvs[0].score - pc.max_blunder_tolerance ? 30 : -100);
        if (atk_val > max_atk_score && line.score >= last_complete_pvs[0].score - 120) {
            max_atk_score = atk_val;
            best_atk = static_cast<int>(i);
        }

        // Best sacrifice (only sound/brilliant/temporary/exchange/speculative)
        if (line.sacrifice.is_sacrifice) {
            int srank = 0;
            switch (line.sacrifice.classification) {
                case SacrificeClass::BRILLIANT:   srank = 100; break;
                case SacrificeClass::TEMPORARY:   srank = 85;  break;
                case SacrificeClass::SOUND:       srank = 80;  break;
                case SacrificeClass::EXCHANGE:    srank = 75;  break;
                case SacrificeClass::SPECULATIVE: srank = 50;  break;
                default:                          srank = -1;  break;
            }
            if (srank >= 50 && srank > max_sac_rank) {
                max_sac_rank = srank;
                best_sac = static_cast<int>(i);
                if (srank >= 75) res.has_sound_sacrifice = true;
            }
        }

        // Best tricky move
        if (line.tactical.is_tricky && line.tactical.trickiness_score > max_tricky_score &&
            line.score >= last_complete_pvs[0].score - 120) {
            max_tricky_score = line.tactical.trickiness_score;
            best_tricky = static_cast<int>(i);
        }
    }

    // Tactix Artist 3.0 creative move selection (NEVER chooses an unsound blunder!)
    int chosen_idx = 0;
    std::string artist_reason;
    if (last_complete_pvs.size() > 1) {
        Score top_score = last_complete_pvs[0].score;
        int window = opts.artist_mode ? std::max(0, opts.creativity_window) : pc.max_blunder_tolerance;
        bool is_opening = (board.fullmove() <= 5 && board.game_phase() >= 20);

        auto artist_bonus = [&](const PVLine& l, std::string& tag) -> int {
            int bonus = 0;
            tag.clear();
            // 1. Sound/Brilliant/Temporary/Exchange Sacrifice love!
            if (l.sacrifice.is_sacrifice &&
                (l.sacrifice.classification == SacrificeClass::BRILLIANT ||
                 l.sacrifice.classification == SacrificeClass::SOUND ||
                 l.sacrifice.classification == SacrificeClass::TEMPORARY ||
                 l.sacrifice.classification == SacrificeClass::EXCHANGE)) {
                int sac_b = opts.artist_mode ? (42 * opts.sacrifice_hunger) / 100 : pc.sacrifice_bonus_cap;
                bonus += sac_b;
                tag = sacrifice::class_to_string(l.sacrifice.classification);
            }
            // 2. Underpromotion love (=N, =R, =B when sound!)
            if (opts.prefer_underpromotions && l.move.type() == PROMOTION && l.move.promotion_type() != QUEEN) {
                bonus += 48;
                if (l.tactical.gives_check) bonus += 16;
                if (tag.empty()) tag = "UNDERPROMOTION";
            }
            // 3. Tactical spark (double checks, discovered attacks, royal forks, zwischenzug, king hunts)
            if (opts.artist_mode) {
                if (l.tactical.is_double_check) { bonus += 35; if (tag.empty()) tag = "DOUBLE CHECK"; }
                else if (l.tactical.creates_discovered_attack) { bonus += 26; if (tag.empty()) tag = "DISCOVERED ATTACK"; }
                else if (l.tactical.creates_fork) { bonus += 28; if (tag.empty()) tag = "FORK"; }
                if (l.tactical.is_zwischenzug) { bonus += 24; if (tag.empty()) tag = "ZWISCHENZUG"; }
                if (l.tactical.attacks_enemy_king) bonus += 14;
                if (opts.quiet_brilliance && l.tactical.is_quiet_tactic) { bonus += 18; if (tag.empty()) tag = "QUIET TACTIC"; }
            }
            if (l.tactical.is_tricky && pc.trickiness_bonus > 0) {
                bonus += (pc.trickiness_bonus * l.tactical.trickiness_score) / 100;
            }
            // 4. Sharp openings: break out of passive 1. Nc3 / 1. Nf3 autopilot
            if (opts.artist_mode && opts.sharp_openings && is_opening) {
                Move m = l.move;
                Piece p = board.piece_on(m.from());
                if (type_of(p) == PAWN) {
                    int tf = file_of(m.to());
                    int rr = relative_rank(board.side(), m.to());
                    if ((tf == 4 || tf == 3) && rr == 3) { // e4 / d4 / e5 / d5
                        bonus += 24;
                        if (tag.empty()) tag = "SHARP CENTER PAWN";
                    } else if ((tf == 2 || tf == 5) && rr == 3) { // c4 / f4 / c5 / f5 gambits!
                        bonus += 20;
                        if (tag.empty()) tag = "SHARP FLANK PAWN";
                    }
                }
            }
            return bonus;
        };

        std::string best_tag;
        int best_pref = last_complete_pvs[0].score + artist_bonus(last_complete_pvs[0], best_tag);
        artist_reason = best_tag;

        for (size_t i = 1; i < last_complete_pvs.size(); ++i) {
            const PVLine& l = last_complete_pvs[i];
            // STRICT SAFETY GUARDRAIL: never sacrifice/gamble away more than Creativity Window!
            if (is_mate_score(top_score) && top_score > 0 && !(is_mate_score(l.score) && l.score > 0)) continue;
            if (l.score < top_score - window) continue;
            if (l.sacrifice.is_sacrifice &&
                (l.sacrifice.classification == SacrificeClass::BLUNDER ||
                 l.sacrifice.classification == SacrificeClass::DUBIOUS)) continue;

            std::string tag;
            int bonus = artist_bonus(l, tag);
            if (bonus > 0 && (l.score + bonus > best_pref)) {
                best_pref = l.score + bonus;
                chosen_idx = static_cast<int>(i);
                artist_reason = tag;
            }
        }
    }
    if (opts.artist_mode && opts.log_creative_moves && !artist_reason.empty() && on_info) {
        on_info("info string ARTIST: " + last_complete_pvs[chosen_idx].san + " [" + artist_reason + "]");
    }
    res.artist_note = artist_reason;

    res.pvs = last_complete_pvs;
    res.best_move = last_complete_pvs[chosen_idx].move;
    res.best_score = last_complete_pvs[chosen_idx].score;
    res.ponder_move = last_complete_pvs[chosen_idx].pv.size() > 1 ? last_complete_pvs[chosen_idx].pv[1] : MOVE_NONE;
    res.nodes = nodes;
    res.time_ms = std::max<int64_t>(1, elapsed_ms());
    res.nps = (nodes * 1000ULL) / static_cast<uint64_t>(res.time_ms);
    res.best_objective_idx = best_obj;
    res.best_attacking_idx = best_atk;
    res.best_sacrifice_idx = best_sac;
    res.best_tricky_idx = best_tricky;

    return res;
}

std::string SearchEngine::format_uci_info(const PVLine& line, int hashfull) {
    std::ostringstream ss;
    ss << "info depth " << line.depth
       << " seldepth " << line.seldepth
       << " multipv " << line.rank;
    if (is_mate_score(line.score)) {
        ss << " score mate " << mate_in_moves(line.score);
    } else {
        ss << " score cp " << line.score;
    }
    ss << " nodes " << line.nodes
       << " nps " << line.nps
       << " hashfull " << hashfull
       << " time " << line.time_ms
       << " pv";
    for (Move m : line.pv) ss << " " << m.to_uci();
    return ss.str();
}

namespace {
    std::string json_escape(const std::string& s) {
        std::string out;
        for (char c : s) {
            if (c == '"') out += "\\\"";
            else if (c == '\\') out += "\\\\";
            else if (c == '\n') out += "\\n";
            else if (c == '\r') out += "";
            else out += c;
        }
        return out;
    }
}

std::string SearchEngine::export_analysis_json(const Board& board, const SearchResult& res, PersonalityType ptype) {
    std::ostringstream ss;
    ss << "{\n";
    ss << "  \"fen\": \"" << json_escape(board.to_fen()) << "\",\n";
    ss << "  \"personality\": \"" << json_escape(personality::to_string(ptype)) << "\",\n";
    ss << "  \"depth\": " << res.depth << ",\n";
    ss << "  \"seldepth\": " << res.seldepth << ",\n";
    ss << "  \"nodes\": " << res.nodes << ",\n";
    ss << "  \"nps\": " << res.nps << ",\n";
    ss << "  \"time_ms\": " << res.time_ms << ",\n";
    ss << "  \"best_move\": \"" << res.best_move.to_uci() << "\",\n";
    ss << "  \"has_sound_sacrifice\": " << (res.has_sound_sacrifice ? "true" : "false") << ",\n";
    ss << "  \"sacrifice_message\": \"" << (res.has_sound_sacrifice ? "Validated sacrifice candidate found." : "No sufficiently compensated sacrifice found.") << "\",\n";
    ss << "  \"best_objective_idx\": " << res.best_objective_idx << ",\n";
    ss << "  \"best_attacking_idx\": " << res.best_attacking_idx << ",\n";
    ss << "  \"best_sacrifice_idx\": " << res.best_sacrifice_idx << ",\n";
    ss << "  \"best_tricky_idx\": " << res.best_tricky_idx << ",\n";
    ss << "  \"pvs\": [\n";
    for (size_t i = 0; i < res.pvs.size(); ++i) {
        const PVLine& l = res.pvs[i];
        ss << "    {\n";
        ss << "      \"rank\": " << l.rank << ",\n";
        ss << "      \"move\": \"" << l.move.to_uci() << "\",\n";
        ss << "      \"san\": \"" << json_escape(l.san) << "\",\n";
        ss << "      \"score_cp\": " << l.score << ",\n";
        ss << "      \"is_mate\": " << (is_mate_score(l.score) ? "true" : "false") << ",\n";
        ss << "      \"mate_in\": " << (is_mate_score(l.score) ? mate_in_moves(l.score) : 0) << ",\n";
        ss << "      \"depth\": " << l.depth << ",\n";
        ss << "      \"seldepth\": " << l.seldepth << ",\n";
        ss << "      \"material_balance\": " << l.material_balance << ",\n";
        ss << "      \"tactical_explanation\": \"" << json_escape(l.tactical.explanation) << "\",\n";
        ss << "      \"is_tricky\": " << (l.tactical.is_tricky ? "true" : "false") << ",\n";
        ss << "      \"trickiness_score\": " << l.tactical.trickiness_score << ",\n";
        ss << "      \"is_sacrifice\": " << (l.sacrifice.is_sacrifice ? "true" : "false") << ",\n";
        ss << "      \"sacrifice_class\": \"" << json_escape(sacrifice::class_to_string(l.sacrifice.classification)) << "\",\n";
        ss << "      \"sacrificed_piece\": \"" << json_escape(l.sacrifice.sacrificed_piece) << "\",\n";
        ss << "      \"material_given_up\": " << l.sacrifice.material_given_up << ",\n";
        ss << "      \"material_recovered\": " << l.sacrifice.material_recovered << ",\n";
        ss << "      \"eval_before\": " << l.sacrifice.eval_before << ",\n";
        ss << "      \"eval_after\": " << l.sacrifice.eval_after << ",\n";
        ss << "      \"best_reply\": \"" << json_escape(l.sacrifice.best_opponent_reply_san) << "\",\n";
        ss << "      \"compensation\": \"" << json_escape(l.sacrifice.compensation_summary) << "\",\n";
        ss << "      \"continuation\": \"" << json_escape(l.sacrifice.attack_continuation) << "\",\n";
        ss << "      \"confidence\": " << l.sacrifice.confidence_pct << ",\n";
        ss << "      \"pv\": \"";
        for (size_t k = 0; k < l.pv.size(); ++k) {
            if (k > 0) ss << " ";
            ss << l.pv[k].to_uci();
        }
        ss << "\"\n";
        ss << "    }" << (i + 1 < res.pvs.size() ? "," : "") << "\n";
    }
    ss << "  ]\n";
    ss << "}";
    return ss.str();
}

} // namespace tactix
