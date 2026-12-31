#include "intelligence.h"
#include "evaluate.h"
#include "movegen.h"
#include "endgame.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace tactix {

namespace {
    std::string json_esc(const std::string& s) {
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

    int count_legal_checks(Board& board) {
        MoveList legal;
        movegen::generate_legal(board, legal);
        int checks = 0;
        UndoInfo u;
        for (int i = 0; i < legal.size(); ++i) {
            if (board.make_move(legal[i], u)) {
                if (board.in_check()) checks++;
                board.unmake_move(legal[i], u);
            }
        }
        return checks;
    }

    bool has_material_offer_pending(Board& board) {
        Color us = board.side();
        Color them = ~us;
        Bitboard enemy_pieces = board.pieces(them) & ~board.pieces(them, PAWN) & ~board.pieces(them, KING);
        while (enemy_pieces) {
            Square s = pop_lsb(enemy_pieces);
            if (board.is_square_attacked(s, us) && !board.is_square_attacked(s, them)) {
                return true;
            }
            // Also detect exchange/piece hanging to a pawn
            if (pawn_attacks(them, s) & board.pieces(us, PAWN)) {
                return true;
            }
        }
        return false;
    }
}

std::string OpponentProfile::summary() const {
    std::ostringstream ss;
    ss << "games=" << games_observed
       << ", oversights=" << tactical_oversights
       << ", king_safety=" << king_safety_issues
       << ", passive_def=" << passive_defenses
       << ", premature_ex=" << premature_exchanges
       << ", endgame_err=" << endgame_errors
       << ", missed_zw=" << missed_zwischenzugs
       << ", imbalance_err=" << imbalance_errors;
    return ss.str();
}

std::string intelligence::intensity_to_string(AnalysisIntensity i) {
    switch (i) {
        case AnalysisIntensity::LOW:     return "LOW";
        case AnalysisIntensity::MEDIUM:  return "MEDIUM";
        case AnalysisIntensity::HIGH:    return "HIGH";
        case AnalysisIntensity::EXTREME: return "EXTREME";
        default:                         return "MEDIUM";
    }
}

AnalysisIntensity intelligence::intensity_from_string(const std::string& s) {
    if (s == "LOW" || s == "low" || s == "0") return AnalysisIntensity::LOW;
    if (s == "HIGH" || s == "high" || s == "2") return AnalysisIntensity::HIGH;
    if (s == "EXTREME" || s == "extreme" || s == "3") return AnalysisIntensity::EXTREME;
    return AnalysisIntensity::MEDIUM;
}

std::string intelligence::opponent_mode_to_string(OpponentMode m) {
    switch (m) {
        case OpponentMode::PRACTICAL_EXPLOITATION: return "PRACTICAL EXPLOITATION";
        case OpponentMode::ADAPTIVE_PERSONALITY:   return "ADAPTIVE PERSONALITY";
        default:                                   return "PURE STRENGTH";
    }
}

OpponentMode intelligence::opponent_mode_from_string(const std::string& s) {
    if (s.find("PRACTICAL") != std::string::npos || s.find("practical") != std::string::npos || s == "1")
        return OpponentMode::PRACTICAL_EXPLOITATION;
    if (s.find("ADAPTIVE") != std::string::npos || s.find("adaptive") != std::string::npos || s == "2")
        return OpponentMode::ADAPTIVE_PERSONALITY;
    return OpponentMode::PURE_STRENGTH;
}

// Module 3: Practical Difficulty Evaluator (0..100, separate from objective eval)
int intelligence::evaluate_practical_difficulty(Board& board, const SearchResult& sr) {
    if (sr.pvs.empty()) return 0;

    int diff = 15;
    // 1. Spread between best move and 2nd/3rd move (narrow escape = hard to defend!)
    if (sr.pvs.size() >= 2) {
        int gap12 = std::abs(sr.pvs[0].score - sr.pvs[1].score);
        if (gap12 >= 180) diff += 28;
        else if (gap12 >= 90) diff += 18;
        else if (gap12 >= 40) diff += 10;
    }

    // 2. Count credible moves within 80 cp of best
    int credible = 0;
    for (const auto& pv : sr.pvs) {
        if (pv.score >= sr.pvs[0].score - 80) credible++;
    }
    if (credible == 1) diff += 20;
    else if (credible == 2) diff += 10;

    // 3. Position complexity (material + attackers + checks)
    int phase = board.game_phase();
    diff += std::min(15, (phase * 15) / 24);

    EvalBreakdown bd = eval::evaluate_detailed(board);
    int max_danger = std::max(bd.white_king_danger, bd.black_king_danger);
    diff += std::min(20, max_danger / 15);

    if (board.in_check()) diff += 12;
    return std::clamp(diff, 0, 100);
}

// Module 5: Attack Momentum Engine
AttackMomentumReport intelligence::evaluate_attack_momentum(Board& board, Color attacker) {
    AttackMomentumReport rep;
    Color defender = ~attacker;
    Square def_king = board.king_square(defender);
    Bitboard kzone = KingZoneBB[defender][def_king];
    Bitboard occ = board.occupied();

    int active = 0;
    int weighted = 0;
    Bitboard attackers_bb = board.pieces(attacker) & ~board.pieces(attacker, PAWN) & ~board.pieces(attacker, KING);
    while (attackers_bb) {
        Square s = pop_lsb(attackers_bb);
        PieceType pt = type_of(board.piece_on(s));
        Bitboard att = attacks_bb(pt, s, occ);
        if (att & kzone) {
            active++;
            weighted += (pt == QUEEN ? 4 : pt == ROOK ? 3 : 2);
        }
    }

    // Escape squares around defender king
    int escape = 0;
    Bitboard k_moves = king_attacks(def_king) & ~board.pieces(defender);
    while (k_moves) {
        Square sq = pop_lsb(k_moves);
        if (!board.is_square_attacked(sq, attacker)) escape++;
    }

    // Checks available if attacker is to move
    int checks = 0;
    if (board.side() == attacker) {
        checks = count_legal_checks(board);
    }

    // Open files around enemy king
    int open_near = 0;
    int kf = file_of(def_king);
    for (int f = std::max(0, kf - 1); f <= std::min(7, kf + 1); ++f) {
        if ((file_bb(f) & board.pieces(defender, PAWN)) == 0) open_near++;
    }

    rep.active_attackers = active;
    rep.available_checks = checks;
    rep.escape_squares = escape;

    int raw = weighted * 8 + open_near * 10 + checks * 9 + std::max(0, 4 - escape) * 8;
    rep.score = std::clamp(raw, 0, 100);

    if (active >= 3 && rep.score >= 65) {
        rep.level = AttackMomentumClass::GENUINE_DANGEROUS;
        rep.label = "GENUINE DANGEROUS ATTACK";
        rep.justification = "Multiple coordinated pieces pressuring an exposed king with checks and restricted escape squares.";
    } else if (active >= 2 && rep.score >= 42) {
        rep.level = AttackMomentumClass::PROMISING;
        rep.label = "PROMISING ATTACK";
        rep.justification = "Meaningful attacking pressure exists, but defense remains playable if coordinated.";
    } else if (active >= 1 && rep.score >= 22) {
        rep.level = AttackMomentumClass::SUPERFICIAL;
        rep.label = "SUPERFICIAL ATTACK";
        rep.justification = "Limited attacking participation; opponent can likely consolidate or trade pieces.";
    } else {
        rep.level = AttackMomentumClass::EXHAUSTED;
        rep.label = "EXHAUSTED / NO ATTACK";
        rep.justification = "Insufficient active pieces near the enemy king to sustain an attack.";
    }
    return rep;
}

// Module 6: Material Imbalance Intelligence
MaterialImbalanceReport intelligence::evaluate_material_imbalance(const Board& board) {
    MaterialImbalanceReport rep;
    Color us = board.side();
    Color them = ~us;

    int w_q = board.count(us, QUEEN),  b_q = board.count(them, QUEEN);
    int w_r = board.count(us, ROOK),   b_r = board.count(them, ROOK);
    int w_b = board.count(us, BISHOP), b_b = board.count(them, BISHOP);
    int w_n = board.count(us, KNIGHT), b_n = board.count(them, KNIGHT);
    int w_p = board.count(us, PAWN),   b_p = board.count(them, PAWN);

    int d_q = w_q - b_q;
    int d_r = w_r - b_r;
    int d_min = (w_b + w_n) - (b_b + b_n);
    int d_p = w_p - b_p;

    if (d_q == 1 && d_r == 0 && d_min <= -2) {
        rep.pattern = "Queen vs multiple minor pieces";
        rep.adjustment_cp = (d_min == -3) ? -25 : 25;
        rep.explanation = "Queen mobility vs coordinated minor pieces depends heavily on king safety and open lines.";
    } else if (d_r == 1 && d_min == -2) {
        rep.pattern = "Rook vs two minor pieces";
        rep.adjustment_cp = (board.game_phase() >= 10) ? -45 : -20;
        rep.explanation = "Two minor pieces generally outperform a rook in the middlegame unless the rook has open files.";
    } else if (d_r == -1 && d_min == 2) {
        rep.pattern = "Two minor pieces vs rook";
        rep.adjustment_cp = (board.game_phase() >= 10) ? 45 : 20;
        rep.explanation = "Two minor pieces coordinate strongly in middlegame imbalances.";
    } else if (d_r == 1 && d_min == -1) {
        rep.pattern = "Exchange up (R vs minor)";
        rep.adjustment_cp = (d_p >= 0) ? 15 : -10;
        rep.explanation = "Exchange advantage depends on open files and whether the minor piece dominates an outpost.";
    } else if (d_r == -1 && d_min == 1) {
        rep.pattern = "Exchange sacrifice (minor vs R)";
        rep.adjustment_cp = (d_p >= 1) ? 20 : 0;
        rep.explanation = "A strong minor piece plus pawn(s) can fully compensate for an exchange.";
    } else if (d_q == 0 && d_r == 0 && d_min == 0 && w_b == 2 && b_b < 2) {
        rep.pattern = "Bishop pair advantage";
        rep.adjustment_cp = 35;
        rep.explanation = "Bishop pair gains strength in open positions and endgames.";
    } else if (std::abs(d_p) >= 2 && d_q == 0 && d_r == 0 && d_min == 0) {
        rep.pattern = "Pawn structure imbalance";
        rep.adjustment_cp = d_p * 12;
        rep.explanation = "Pure pawn-count imbalance evaluated alongside king safety and passed pawns.";
    } else {
        rep.pattern = "Balanced / standard material";
        rep.adjustment_cp = 0;
        rep.explanation = "No major structural piece-type imbalance detected.";
    }
    return rep;
}

// Module 8: Fortress Detector
FortressReport intelligence::detect_fortress(const Board& board) {
    FortressReport rep;
    int score = 0;

    // 1. Opposite-colored bishops
    if (board.count(WHITE, BISHOP) == 1 && board.count(BLACK, BISHOP) == 1 &&
        board.count(WHITE, QUEEN) == 0 && board.count(BLACK, QUEEN) == 0) {
        bool wd = (board.pieces(WHITE, BISHOP) & DARK_SQUARES_BB) != 0;
        bool bd = (board.pieces(BLACK, BISHOP) & DARK_SQUARES_BB) != 0;
        if (wd != bd) {
            score += 42;
            rep.indicators.push_back("opposite-colored bishops");
        }
    }

    // 2. Closed pawn center / locked pawn chains
    Bitboard wp = board.pieces(WHITE, PAWN);
    Bitboard bp = board.pieces(BLACK, PAWN);
    Bitboard blocked = shift_bb<8>(wp) & bp;
    int blocked_cnt = popcount(blocked);
    if (blocked_cnt >= 3) {
        score += 32;
        rep.indicators.push_back("closed/blockaded pawn chain");
    } else if (blocked_cnt == 2) {
        score += 14;
    }

    // 3. No open files
    int open_files = 0;
    for (int f = 0; f < 8; ++f) {
        if ((file_bb(f) & (wp | bp)) == 0) open_files++;
    }
    if (open_files == 0 && popcount(wp | bp) >= 6) {
        score += 22;
        rep.indicators.push_back("no open files for entry");
    }

    // 4. Low material / theoretical endgame drawish scaling
    int sf_w = endgame::scale_factor(board, WHITE);
    int sf_b = endgame::scale_factor(board, BLACK);
    if (sf_w <= 32 || sf_b <= 32) {
        score += 28;
        rep.indicators.push_back("drawish endgame scaling");
    }

    // 5. Repetition / draw flag
    if (board.is_draw(0)) {
        score = 100;
        rep.indicators.push_back("repetition/fifty-move draw");
    }

    rep.draw_tendency = std::clamp(score, 0, 100);
    rep.is_fortress_candidate = (rep.draw_tendency >= 50);
    if (rep.is_fortress_candidate) {
        std::ostringstream ss;
        ss << "Fortress candidate (" << rep.draw_tendency << "% draw tendency): ";
        for (size_t i = 0; i < rep.indicators.size(); ++i) {
            if (i > 0) ss << ", ";
            ss << rep.indicators[i];
        }
        rep.summary = ss.str();
    } else {
        rep.summary = "No fortress detected; progress remains feasible.";
    }
    return rep;
}

// Module 10: Initiative Tracker
InitiativeReport intelligence::track_initiative(Board& board, const SearchResult& sr) {
    InitiativeReport rep;
    EvalBreakdown bd = eval::evaluate_detailed(board);
    Color us = board.side();
    int adv = bd.mobility + bd.king_attack + bd.initiative + bd.threats;
    if (!sr.pvs.empty()) adv += sr.pvs[0].score / 6;

    rep.holder = (adv >= 0) ? us : ~us;
    rep.intensity = std::clamp(std::abs(adv) / 3, 10, 100);

    if (board.game_phase() >= 14 && rep.intensity >= 60) {
        rep.persistence = "Sustainable";
    } else if (rep.intensity >= 35) {
        rep.persistence = "Moderate";
    } else {
        rep.persistence = "Temporary";
    }

    rep.justification = (rep.holder == us ? "Side to move " : "Opponent ") +
                        std::string("controls tempo with intensity ") + std::to_string(rep.intensity) +
                        "/100 (" + rep.persistence + ").";
    return rep;
}

// Module 4: Counter-Sacrifice Intelligence
CounterSacrificeReport intelligence::analyze_counter_sacrifice(Board& board, const SearchResult& sr) {
    CounterSacrificeReport rep;
    bool offer = has_material_offer_pending(board);
    rep.opponent_offered_material = offer;
    if (!offer || sr.pvs.empty()) {
        rep.recommendation = "No pending sacrifice offer";
        rep.reason = "Opponent has not left material en prise for a tactical offer.";
        return rep;
    }

    const PVLine& best = sr.pvs[0];
    bool best_captures = board.is_capture(best.move);
    if (best.sacrifice.is_sacrifice &&
        (best.sacrifice.classification == SacrificeClass::BRILLIANT ||
         best.sacrifice.classification == SacrificeClass::SOUND ||
         best.sacrifice.classification == SacrificeClass::TEMPORARY)) {
        rep.safe_to_accept = false;
        rep.recommendation = "Counter-sacrifice candidate";
        rep.reason = "Engine prefers its own counter-sacrifice (" + best.san + ") over passively accepting.";
    } else if (best_captures && best.score >= 50) {
        rep.safe_to_accept = true;
        rep.recommendation = "Accept safely";
        rep.reason = "Main search confirms capturing (" + best.san + ") holds a sound advantage against best counterplay.";
    } else {
        rep.safe_to_accept = false;
        rep.recommendation = "Decline / consolidate";
        rep.reason = "Engine prefers declining the offered material with " + best.san + " to maintain control.";
    }
    return rep;
}

// Module 9: Prophylactic Intelligence
int intelligence::evaluate_prophylaxis(Board& board, Move m) {
    if (!m.is_ok() || board.is_capture(m)) return 0;
    Color us = board.side();
    Color them = ~us;

    EvalBreakdown before = eval::evaluate_detailed(board);
    UndoInfo u;
    if (!board.make_move(m, u)) return 0;
    if (board.in_check()) {
        board.unmake_move(m, u);
        return 0;
    }

    EvalBreakdown after = eval::evaluate_detailed(board);
    // Flip sign since side switched
    int enemy_katt_before = before.king_attack; // wait before was from `us` view
    int enemy_danger_drop = (them == WHITE ? (before.black_king_danger - after.black_king_danger)
                                           : (before.white_king_danger - after.white_king_danger));
    int mob_drop = std::max(0, after.mobility * -1 - before.mobility);
    (void)enemy_katt_before; (void)mob_drop;

    board.unmake_move(m, u);

    int score = 0;
    if (enemy_danger_drop > 0) score += std::min(60, enemy_danger_drop);
    if (type_of(board.piece_on(m.from())) == PAWN && relative_rank(us, m.to()) == 2) {
        score += 18; // loft / pawn shelter prophylaxis
    }
    if (after.king_safety < before.king_safety) { // from enemy view, smaller = safer for us
        score += 16;
    }
    return std::clamp(score, 0, 100);
}

// Module 2: Zwischenzug Intelligence
bool intelligence::detect_zwischenzug(Board& board, Move m, Score eval_before, Score eval_after) {
    if (!m.is_ok()) return false;
    Color us = board.side();
    Color them = ~us;

    // Was a high-value piece of ours attacked?
    bool big_piece_attacked = false;
    Bitboard ours = board.pieces(us, QUEEN) | board.pieces(us, ROOK);
    while (ours) {
        if (board.is_square_attacked(pop_lsb(ours), them)) {
            big_piece_attacked = true;
            break;
        }
    }
    if (!big_piece_attacked) return false;

    UndoInfo u;
    if (!board.make_move(m, u)) return false;
    bool gives_chk = board.in_check();
    board.unmake_move(m, u);

    return (gives_chk || (eval_after >= eval_before && !board.is_capture(m)));
}

// Module 1: Quiet Move Discovery Engine
bool intelligence::detect_quiet_discovery(Board& board, Move m, Score eval_before, Score eval_after, int& quiet_score, std::string& reason) {
    quiet_score = 0;
    if (!m.is_ok() || board.is_capture(m) || m.type() == PROMOTION) return false;

    UndoInfo u;
    if (!board.make_move(m, u)) return false;
    bool gives_chk = board.in_check();
    board.unmake_move(m, u);
    if (gives_chk) return false;

    TacticalReport tr = tactical::analyze_move(board, m, eval_before, eval_after, true);
    int proph = evaluate_prophylaxis(board, m);
    int delta = eval_after - eval_before;

    int s = 0;
    std::vector<std::string> tags;
    if (tr.is_quiet_tactic) { s += 38; tags.push_back("quiet tactical threat"); }
    if (tr.creates_pin || tr.creates_discovered_attack) { s += 26; tags.push_back("latent pin/discovery"); }
    if (tr.is_unusual_retreat) { s += 20; tags.push_back("repositioning retreat"); }
    if (tr.attacks_enemy_king) { s += 18; tags.push_back("quiet king pressure"); }
    if (proph >= 25) { s += 22; tags.push_back("prophylactic restriction"); }
    if (delta >= 25) { s += 16; tags.push_back("strong positional gain"); }

    quiet_score = std::clamp(s, 0, 100);
    if (quiet_score >= 30 && !tags.empty()) {
        std::ostringstream ss;
        for (size_t i = 0; i < tags.size(); ++i) {
            if (i > 0) ss << ", ";
            ss << tags[i];
        }
        reason = ss.str();
        return true;
    }
    return false;
}

// Module 11: Extended Tactical Motif Recognition Library
std::vector<std::string> intelligence::detect_extended_motifs(Board& board, Move m, Score eval_before, Score eval_after) {
    TacticalReport tr = tactical::analyze_move(board, m, eval_before, eval_after, true);
    std::vector<std::string> motifs = tr.motifs;
    Color us = board.side();
    Color them = ~us;

    if (m.type() == PROMOTION) motifs.push_back("promotion tactic");

    // Back-rank weakness detection
    Square enemy_k = board.king_square(them);
    int back_r = (them == BLACK) ? 7 : 0;
    if (rank_of(enemy_k) == back_r) {
        Bitboard ahead = king_attacks(enemy_k) & rank_bb(them == BLACK ? 6 : 1) & board.pieces(them, PAWN);
        if (popcount(ahead) >= 2 && (rank_of(m.to()) == back_r)) {
            motifs.push_back("back-rank weakness");
        }
    }

    // Mating net hint
    if (is_mate_score(eval_after) && eval_after > 0) {
        motifs.push_back("mating net");
    }

    // Perpetual / draw resource hint
    if (eval_before <= -150 && std::abs(eval_after) <= 30 && tr.gives_check) {
        motifs.push_back("perpetual check");
    }

    // Attraction / deflection / clearance heuristic on sacrifices
    int est = 0; PieceType spt = NO_PIECE_TYPE;
    if (sacrifice::is_candidate_sacrifice(board, m, est, spt)) {
        if (tr.gives_check) motifs.push_back("attraction / deflection");
        else motifs.push_back("clearance / interference");
    }

    if (detect_zwischenzug(board, m, eval_before, eval_after)) {
        if (std::find(motifs.begin(), motifs.end(), "zwischenzug") == motifs.end()) {
            motifs.push_back("zwischenzug");
        }
    }

    return motifs;
}

// Module 7: Trap Architect
TrapReport intelligence::analyze_trap(Board& board, const PVLine& pv_line, Score best_score) {
    TrapReport rep;
    rep.move_san = pv_line.san;
    rep.eval_best_defense = pv_line.score;
    rep.best_defense_san = pv_line.sacrifice.best_opponent_reply_san;

    bool tricky_or_sac = pv_line.tactical.is_tricky || pv_line.sacrifice.is_sacrifice;
    if (!tricky_or_sac) return rep;

    rep.is_trap_candidate = true;
    rep.is_sound = (pv_line.score >= best_score - 60);
    if (rep.is_sound) {
        rep.justification = "Objectively sound trap creating practical problems (" + pv_line.tactical.explanation + ").";
        rep.blunder_consequence = "Inaccurate defense risks tactical collapse or decisive material loss.";
    } else {
        rep.justification = "Unsound/hope-chess trap that fails against best defense.";
        rep.blunder_consequence = "Only works if opponent blunders; engine rejects as main choice.";
    }
    return rep;
}

// Module 13: Brilliance Index 2.0 (0..100)
BrillianceReport intelligence::compute_brilliance_index(
    Board& board,
    const PVLine& line,
    Score best_score,
    Score second_best_score,
    int practical_difficulty,
    const std::vector<std::string>& motifs,
    bool is_quiet_discovery,
    bool is_zwischenzug
) {
    BrillianceReport rep;
    int delta_vs_best = line.score - best_score;
    rep.objectively_sound = (delta_vs_best >= -30);

    // Unsound moves NEVER receive a high brilliance score
    if (delta_vs_best <= -120 ||
        (line.sacrifice.is_sacrifice &&
         (line.sacrifice.classification == SacrificeClass::BLUNDER ||
          line.sacrifice.classification == SacrificeClass::DUBIOUS))) {
        rep.index = std::min(30, 15 + static_cast<int>(motifs.size()) * 4);
        rep.category = "Ordinary / Unsound";
        rep.objectively_sound = false;
        rep.rationale = "Fails objective refutation against best defense.";
        return rep;
    }

    int idx = 20;
    // Sacrifice soundness & quality
    if (line.sacrifice.is_sacrifice) {
        if (line.sacrifice.classification == SacrificeClass::BRILLIANT) idx += 45;
        else if (line.sacrifice.classification == SacrificeClass::TEMPORARY) idx += 32;
        else if (line.sacrifice.classification == SacrificeClass::SOUND) idx += 28;
        else if (line.sacrifice.classification == SacrificeClass::EXCHANGE) idx += 26;
        else idx += 12;
    }

    // Move uniqueness (margin over second best)
    if (line.rank == 1 && best_score - second_best_score >= 120) idx += 18;
    else if (line.rank == 1 && best_score - second_best_score >= 50) idx += 10;

    // Quiet brilliance / zwischenzug / motif richness
    if (is_quiet_discovery) idx += 16;
    if (is_zwischenzug) idx += 14;
    idx += std::min(15, static_cast<int>(motifs.size()) * 5);

    // Practical difficulty bonus
    idx += practical_difficulty / 10;

    rep.index = std::clamp(idx, 0, 100);
    if (rep.index >= 90)      rep.category = "Exceptional";
    else if (rep.index >= 80) rep.category = "Highly creative";
    else if (rep.index >= 70) rep.category = "Interesting and difficult";
    else if (rep.index >= 50) rep.category = "Unusual or strategically creative";
    else                      rep.category = "Ordinary";

    std::ostringstream ss;
    ss << rep.category << " (soundness=" << (rep.objectively_sound ? "verified" : "suspect")
       << ", motifs=" << motifs.size() << ")";
    rep.rationale = ss.str();
    return rep;
}

// Module 15: Specialist Analysis Architecture + Decision & Validation Layer
IntelligenceLabReport intelligence::run_intelligence_lab(
    Board& board,
    SearchEngine& engine,
    int depth,
    int multipv,
    const IntelligenceConfig& cfg,
    AnalysisIntensity intensity,
    const OpponentProfile& opp
) {
    IntelligenceLabReport lab;
    lab.fen = board.to_fen();
    lab.personality = personality::to_string(engine.options().personality);
    lab.intensity = intensity_to_string(intensity);

    int eff_depth = depth;
    if (intensity == AnalysisIntensity::LOW) eff_depth = std::max(4, depth - 1);
    else if (intensity == AnalysisIntensity::HIGH) eff_depth = std::min(10, depth + 1);
    else if (intensity == AnalysisIntensity::EXTREME) eff_depth = std::min(12, depth + 2);

    SearchLimits lim;
    lim.max_depth = eff_depth;
    lim.multipv = std::clamp(multipv, 1, 10);

    SearchResult sr = engine.search(board, lim);

    lab.depth = sr.depth;
    lab.seldepth = sr.seldepth;
    lab.nodes = sr.nodes;
    lab.nps = sr.nps;
    lab.time_ms = sr.time_ms;
    lab.objective_eval = sr.best_score;

    if (!cfg.enabled || sr.pvs.empty()) {
        lab.decision_note = cfg.enabled ? "No legal moves available." : "Advanced Intelligence disabled; pure main search used.";
        return lab;
    }

    Score root_static = eval::evaluate(board, engine.options().personality);
    Score best_score = sr.pvs[0].score;
    Score second_score = sr.pvs.size() > 1 ? sr.pvs[1].score : best_score;

    lab.practical_difficulty = cfg.practical_difficulty ? evaluate_practical_difficulty(board, sr) : 0;
    lab.attack_momentum = evaluate_attack_momentum(board, board.side());
    lab.material_imbalance = evaluate_material_imbalance(board);
    lab.fortress = cfg.fortress_detection ? detect_fortress(board) : FortressReport{};
    lab.initiative = cfg.initiative_tracking ? track_initiative(board, sr) : InitiativeReport{};
    lab.counter_sacrifice = cfg.counter_sacrifice_analysis ? analyze_counter_sacrifice(board, sr) : CounterSacrificeReport{};

    int best_quiet_score = -1;
    int best_def_score = -1;
    int best_tricky_score = -1;
    int best_atk_score = -1;
    int best_sac_rank = -1;

    lab.best_objective_idx = 0;

    for (size_t i = 0; i < sr.pvs.size(); ++i) {
        const PVLine& l = sr.pvs[i];
        CandidateIntelligence ci;
        ci.pv_index = static_cast<int>(i);
        ci.move = l.move;
        ci.san = l.san;
        ci.score = l.score;
        ci.depth = l.depth;
        ci.material_balance = l.material_balance;
        ci.best_reply_san = l.sacrifice.best_opponent_reply_san;
        ci.sacrifice = l.sacrifice;

        std::ostringstream pv_ss;
        for (size_t k = 0; k < l.pv.size(); ++k) {
            if (k > 0) pv_ss << " ";
            pv_ss << l.pv[k].to_uci();
        }
        ci.pv_uci = pv_ss.str();

        ci.motifs = detect_extended_motifs(board, l.move, root_static, l.score);
        ci.is_zwischenzug = cfg.zwischenzug_detection && detect_zwischenzug(board, l.move, root_static, l.score);

        std::string quiet_reason;
        if (cfg.quiet_move_search) {
            ci.is_quiet_discovery = detect_quiet_discovery(board, l.move, root_static, l.score, ci.quiet_score, quiet_reason);
        }
        if (cfg.prophylactic_search) {
            ci.prophylaxis_score = evaluate_prophylaxis(board, l.move);
            ci.is_prophylactic = (ci.prophylaxis_score >= 28);
        }
        ci.positional_justification = !quiet_reason.empty() ? quiet_reason : l.tactical.explanation;
        ci.practical_difficulty = lab.practical_difficulty;

        if (cfg.trap_detection) {
            ci.trap = analyze_trap(board, l, best_score);
        }
        if (cfg.brilliance_detection) {
            ci.brilliance = compute_brilliance_index(
                board, l, best_score, second_score, lab.practical_difficulty,
                ci.motifs, ci.is_quiet_discovery, ci.is_zwischenzug
            );
        }

        // Specialist selection (A-F) — never selects an unsound blunder!
        bool sound_enough = (l.score >= best_score - 120);

        int atk_val = (l.tactical.attacks_enemy_king ? 40 : 0) + (l.tactical.gives_check ? 25 : 0) + l.sacrifice.king_attack_score / 4;
        if (sound_enough && atk_val > best_atk_score) {
            best_atk_score = atk_val;
            lab.best_attacking_idx = static_cast<int>(i);
        }

        if (l.sacrifice.is_sacrifice && cfg.sacrifice_intelligence) {
            int srank = 0;
            if (l.sacrifice.classification == SacrificeClass::BRILLIANT) srank = 100;
            else if (l.sacrifice.classification == SacrificeClass::TEMPORARY) srank = 85;
            else if (l.sacrifice.classification == SacrificeClass::SOUND) srank = 80;
            else if (l.sacrifice.classification == SacrificeClass::EXCHANGE) srank = 75;
            if (srank > best_sac_rank) {
                best_sac_rank = srank;
                lab.best_sacrifice_idx = static_cast<int>(i);
            }
        }

        if (sound_enough && ci.is_quiet_discovery && ci.quiet_score > best_quiet_score) {
            best_quiet_score = ci.quiet_score;
            lab.best_quiet_idx = static_cast<int>(i);
        }

        if (sound_enough && l.tactical.is_tricky && l.tactical.trickiness_score > best_tricky_score) {
            best_tricky_score = l.tactical.trickiness_score;
            lab.best_tricky_idx = static_cast<int>(i);
        }

        int def_val = ci.prophylaxis_score + (l.tactical.is_defensive_resource ? 45 : 0);
        if (sound_enough && def_val > best_def_score) {
            best_def_score = def_val;
            lab.best_defensive_idx = static_cast<int>(i);
        }

        lab.candidates.push_back(ci);
    }

    // Central Decision & Validation Layer note
    std::ostringstream note;
    note << "Authoritative main search chose " << lab.candidates[0].san
         << " (eval " << lab.objective_eval << " cp). ";
    if (opp.mode == OpponentMode::ADAPTIVE_PERSONALITY && cfg.adaptive_opponent) {
        note << "Adaptive Opponent active (" << opp.summary() << ").";
    } else if (opp.mode == OpponentMode::PRACTICAL_EXPLOITATION) {
        note << "Practical Exploitation mode prioritizes objectively sound complexity.";
    } else {
        note << "Pure Strength mode selects objectively strongest move.";
    }
    lab.decision_note = note.str();

    return lab;
}

std::string intelligence::export_lab_json(const IntelligenceLabReport& r) {
    std::ostringstream ss;
    ss << "{\n";
    ss << "  \"fen\": \"" << json_esc(r.fen) << "\",\n";
    ss << "  \"personality\": \"" << json_esc(r.personality) << "\",\n";
    ss << "  \"intensity\": \"" << json_esc(r.intensity) << "\",\n";
    ss << "  \"depth\": " << r.depth << ",\n";
    ss << "  \"seldepth\": " << r.seldepth << ",\n";
    ss << "  \"nodes\": " << r.nodes << ",\n";
    ss << "  \"nps\": " << r.nps << ",\n";
    ss << "  \"time_ms\": " << r.time_ms << ",\n";
    ss << "  \"objective_eval\": " << r.objective_eval << ",\n";
    ss << "  \"practical_difficulty\": " << r.practical_difficulty << ",\n";
    ss << "  \"decision_note\": \"" << json_esc(r.decision_note) << "\",\n";
    ss << "  \"attack_momentum\": { \"level\": \"" << json_esc(r.attack_momentum.label)
       << "\", \"score\": " << r.attack_momentum.score
       << ", \"active_attackers\": " << r.attack_momentum.active_attackers
       << ", \"available_checks\": " << r.attack_momentum.available_checks
       << ", \"escape_squares\": " << r.attack_momentum.escape_squares
       << ", \"justification\": \"" << json_esc(r.attack_momentum.justification) << "\" },\n";
    ss << "  \"material_imbalance\": { \"pattern\": \"" << json_esc(r.material_imbalance.pattern)
       << "\", \"adjustment_cp\": " << r.material_imbalance.adjustment_cp
       << ", \"explanation\": \"" << json_esc(r.material_imbalance.explanation) << "\" },\n";
    ss << "  \"fortress\": { \"is_candidate\": " << (r.fortress.is_fortress_candidate ? "true" : "false")
       << ", \"draw_tendency\": " << r.fortress.draw_tendency
       << ", \"summary\": \"" << json_esc(r.fortress.summary) << "\" },\n";
    ss << "  \"initiative\": { \"holder\": \"" << (r.initiative.holder == WHITE ? "White" : "Black")
       << "\", \"intensity\": " << r.initiative.intensity
       << ", \"persistence\": \"" << json_esc(r.initiative.persistence)
       << "\", \"justification\": \"" << json_esc(r.initiative.justification) << "\" },\n";
    ss << "  \"counter_sacrifice\": { \"offered\": " << (r.counter_sacrifice.opponent_offered_material ? "true" : "false")
       << ", \"safe_to_accept\": " << (r.counter_sacrifice.safe_to_accept ? "true" : "false")
       << ", \"recommendation\": \"" << json_esc(r.counter_sacrifice.recommendation)
       << "\", \"reason\": \"" << json_esc(r.counter_sacrifice.reason) << "\" },\n";
    ss << "  \"best_objective_idx\": " << r.best_objective_idx << ",\n";
    ss << "  \"best_attacking_idx\": " << r.best_attacking_idx << ",\n";
    ss << "  \"best_sacrifice_idx\": " << r.best_sacrifice_idx << ",\n";
    ss << "  \"best_quiet_idx\": " << r.best_quiet_idx << ",\n";
    ss << "  \"best_tricky_idx\": " << r.best_tricky_idx << ",\n";
    ss << "  \"best_defensive_idx\": " << r.best_defensive_idx << ",\n";
    ss << "  \"candidates\": [\n";
    for (size_t i = 0; i < r.candidates.size(); ++i) {
        const auto& c = r.candidates[i];
        ss << "    {\n";
        ss << "      \"index\": " << c.pv_index << ",\n";
        ss << "      \"move\": \"" << c.move.to_uci() << "\",\n";
        ss << "      \"san\": \"" << json_esc(c.san) << "\",\n";
        ss << "      \"score_cp\": " << c.score << ",\n";
        ss << "      \"is_mate\": " << (is_mate_score(c.score) ? "true" : "false") << ",\n";
        ss << "      \"mate_in\": " << (is_mate_score(c.score) ? mate_in_moves(c.score) : 0) << ",\n";
        ss << "      \"depth\": " << c.depth << ",\n";
        ss << "      \"pv\": \"" << json_esc(c.pv_uci) << "\",\n";
        ss << "      \"best_reply\": \"" << json_esc(c.best_reply_san) << "\",\n";
        ss << "      \"material_balance\": " << c.material_balance << ",\n";
        ss << "      \"is_quiet\": " << (c.is_quiet_discovery ? "true" : "false") << ",\n";
        ss << "      \"quiet_score\": " << c.quiet_score << ",\n";
        ss << "      \"is_zwischenzug\": " << (c.is_zwischenzug ? "true" : "false") << ",\n";
        ss << "      \"is_prophylactic\": " << (c.is_prophylactic ? "true" : "false") << ",\n";
        ss << "      \"prophylaxis_score\": " << c.prophylaxis_score << ",\n";
        ss << "      \"is_sacrifice\": " << (c.sacrifice.is_sacrifice ? "true" : "false") << ",\n";
        ss << "      \"sacrifice_class\": \"" << json_esc(sacrifice::class_to_string(c.sacrifice.classification)) << "\",\n";
        ss << "      \"brilliance_index\": " << c.brilliance.index << ",\n";
        ss << "      \"brilliance_category\": \"" << json_esc(c.brilliance.category) << "\",\n";
        ss << "      \"objectively_sound\": " << (c.brilliance.objectively_sound ? "true" : "false") << ",\n";
        ss << "      \"is_trap\": " << (c.trap.is_trap_candidate ? "true" : "false") << ",\n";
        ss << "      \"trap_sound\": " << (c.trap.is_sound ? "true" : "false") << ",\n";
        ss << "      \"positional_justification\": \"" << json_esc(c.positional_justification) << "\",\n";
        ss << "      \"motifs\": [";
        for (size_t m = 0; m < c.motifs.size(); ++m) {
            if (m > 0) ss << ", ";
            ss << "\"" << json_esc(c.motifs[m]) << "\"";
        }
        ss << "]\n";
        ss << "    }" << (i + 1 < r.candidates.size() ? "," : "") << "\n";
    }
    ss << "  ]\n";
    ss << "}";
    return ss.str();
}

} // namespace tactix
