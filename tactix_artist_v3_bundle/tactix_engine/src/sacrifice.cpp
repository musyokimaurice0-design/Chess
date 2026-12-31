#include "sacrifice.h"
#include "evaluate.h"
#include "tactical.h"
#include <algorithm>
#include <sstream>
#include <cstdlib>

namespace tactix {

std::string sacrifice::class_to_string(SacrificeClass sc) {
    switch (sc) {
        case SacrificeClass::BRILLIANT:   return "BRILLIANT SACRIFICE";
        case SacrificeClass::SOUND:       return "SOUND SACRIFICE";
        case SacrificeClass::SPECULATIVE: return "SPECULATIVE SACRIFICE";
        case SacrificeClass::DUBIOUS:     return "DUBIOUS SACRIFICE";
        case SacrificeClass::BLUNDER:     return "BLUNDER SACRIFICE";
        case SacrificeClass::TEMPORARY:   return "TEMPORARY SACRIFICE";
        case SacrificeClass::EXCHANGE:    return "EXCHANGE SACRIFICE";
        default:                          return "NONE";
    }
}

bool sacrifice::is_candidate_sacrifice(const Board& board, Move m, int& est_given_up, PieceType& sac_pt) {
    est_given_up = 0;
    sac_pt = NO_PIECE_TYPE;
    if (!m.is_ok() || m.type() == CASTLING || m.type() == PROMOTION) return false;

    Piece moving = board.piece_on(m.from());
    if (moving == NO_PIECE) return false;
    PieceType pt = type_of(moving);
    if (pt == KING) return false;

    int see_val = board.see(m);
    if (see_val <= -90) {
        est_given_up = -see_val;
        sac_pt = pt;
        return true;
    }

    // Quiet move placing a piece on an attacked square where SEE is strongly negative
    if (!board.is_capture(m) && board.is_square_attacked(m.to(), ~board.side())) {
        if (see_val <= -90) {
            est_given_up = -see_val;
            sac_pt = pt;
            return true;
        }
    }
    return false;
}

SacrificeAnalysis sacrifice::validate_and_classify(
    Board& board,
    Move m,
    const std::vector<Move>& pv,
    Score eval_before,
    Score eval_after,
    Score eval_best_alt,
    int search_depth,
    PersonalityType ptype
) {
    SacrificeAnalysis out;
    out.move = m;
    out.eval_before = eval_before;
    out.eval_after = eval_after;
    out.eval_best_alt = eval_best_alt;

    int est_given = 0;
    PieceType sac_pt = NO_PIECE_TYPE;
    if (!is_candidate_sacrifice(board, m, est_given, sac_pt)) {
        return out;
    }

    Color us = board.side();
    out.is_sacrifice = true;
    out.san = board.move_to_san(m);
    out.sacrificed_piece = piece_type_name(sac_pt);
    out.material_given_up = est_given;

    // Walk PV to measure real material investment, recovery, and end-position compensation
    int mat_start = board.material_balance(us);
    int mat_min = mat_start;
    int mat_end = mat_start;

    Board sim = board;
    UndoInfo u;
    std::ostringstream pv_ss;
    for (size_t i = 0; i < pv.size() && i < 10; ++i) {
        if (!sim.is_legal_move(pv[i])) break;
        if (i == 1) out.best_opponent_reply_san = sim.move_to_san(pv[i]);
        if (i > 0) pv_ss << " ";
        pv_ss << sim.move_to_san(pv[i]);
        sim.make_move(pv[i], u);
        int cur_mat = sim.material_balance(us);
        if (cur_mat < mat_min) mat_min = cur_mat;
        mat_end = cur_mat;
    }
    out.attack_continuation = pv_ss.str();

    int dip = mat_start - mat_min;
    if (dip > out.material_given_up) out.material_given_up = dip;
    out.net_material_change = mat_end - mat_start;
    out.material_recovered = std::max(0, out.material_given_up + out.net_material_change);

    // Evaluate compensation in resulting PV position from `us` perspective
    EvalBreakdown bd_start = eval::evaluate_detailed(board, ptype);
    EvalBreakdown bd_end = eval::evaluate_detailed(sim, ptype);
    int sign_end = (sim.side() == us) ? 1 : -1;

    int king_att_delta = (sign_end * bd_end.king_attack) - bd_start.king_attack;
    int mob_delta = (sign_end * bd_end.mobility) - bd_start.mobility;
    int init_delta = (sign_end * bd_end.initiative) - bd_start.initiative;
    int pos_delta = ((sign_end * bd_end.space) - bd_start.space) +
                    ((sign_end * bd_end.center) - bd_start.center) +
                    ((sign_end * bd_end.passed_pawns) - bd_start.passed_pawns) +
                    ((sign_end * bd_end.pawn_structure) - bd_start.pawn_structure) +
                    ((sign_end * bd_end.outposts) - bd_start.outposts) +
                    mob_delta / 2;

    out.king_attack_score = std::max(0, king_att_delta);
    out.positional_comp_score = std::max(0, pos_delta);
    out.tactical_comp_score = std::max(0, (eval_after - out.net_material_change) - (eval_before - 0));
    if (is_mate_score(eval_after) && eval_after > 0) {
        out.tactical_comp_score = 1000;
        out.king_attack_score = 1000;
    }

    // Tactical motifs on the sacrifice move itself
    TacticalReport tr = tactical::analyze_move(board, m, eval_before, eval_after, eval_after >= eval_best_alt - 15);
    out.tactical_justification = tr.explanation;

    // Build compensation summary
    std::ostringstream comp_ss;
    if (is_mate_score(eval_after) && eval_after > 0) {
        comp_ss << "Forced checkmate sequence found (M" << mate_in_moves(eval_after) << ")";
    } else if (out.net_material_change >= 0 && dip >= 90) {
        comp_ss << "Material recovered with interest (" << (out.net_material_change >= 0 ? "+" : "")
                << out.net_material_change << " cp net)";
    } else {
        std::vector<std::string> factors;
        if (out.king_attack_score >= 30) factors.push_back("strong king attack");
        if (out.positional_comp_score >= 25) factors.push_back("positional compensation");
        if (init_delta >= 12) factors.push_back("lasting initiative");
        if (mob_delta >= 25) factors.push_back("piece activity");
        if (factors.empty()) factors.push_back("limited measurable compensation");
        for (size_t i = 0; i < factors.size(); ++i) {
            if (i > 0) comp_ss << ", ";
            comp_ss << factors[i];
        }
    }
    out.compensation_summary = comp_ss.str();

    // Classification strictly grounded in search results!
    bool is_exchange = (sac_pt == ROOK && out.material_given_up >= 130 && out.material_given_up <= 260 && out.net_material_change <= -120);
    int delta_vs_alt = eval_after - eval_best_alt;
    int eval_gain = eval_after - eval_before;

    if (eval_after <= -250 || delta_vs_alt <= -220) {
        out.classification = SacrificeClass::BLUNDER;
        out.confidence_pct = std::min(98, 65 + search_depth * 3);
    } else if (is_mate_score(eval_after) && eval_after > 0 && (delta_vs_alt >= -10 || !is_mate_score(eval_best_alt))) {
        out.classification = SacrificeClass::BRILLIANT;
        out.confidence_pct = std::min(99, 80 + search_depth * 2);
    } else if (out.net_material_change >= -20 && dip >= 100 && eval_after >= eval_best_alt - 10) {
        if (eval_after >= 180 && (delta_vs_alt >= 40 || eval_gain >= 120)) {
            out.classification = SacrificeClass::BRILLIANT;
            out.confidence_pct = std::min(96, 70 + search_depth * 3);
        } else {
            out.classification = SacrificeClass::TEMPORARY;
            out.confidence_pct = std::min(94, 65 + search_depth * 3);
        }
    } else if (is_exchange && eval_after >= -40 && delta_vs_alt >= -45) {
        out.classification = SacrificeClass::EXCHANGE;
        out.confidence_pct = std::min(92, 60 + search_depth * 3);
    } else if (eval_after >= 150 && delta_vs_alt >= 35 && out.net_material_change <= -90) {
        out.classification = SacrificeClass::BRILLIANT;
        out.confidence_pct = std::min(95, 65 + search_depth * 3);
    } else if (eval_after >= -35 && delta_vs_alt >= -35) {
        out.classification = SacrificeClass::SOUND;
        out.confidence_pct = std::min(90, 58 + search_depth * 3);
    } else if (eval_after >= -120 && delta_vs_alt >= -110 && out.king_attack_score >= 30) {
        out.classification = SacrificeClass::SPECULATIVE;
        out.confidence_pct = std::min(82, 48 + search_depth * 3);
    } else {
        out.classification = SacrificeClass::DUBIOUS;
        out.confidence_pct = std::min(90, 55 + search_depth * 3);
    }

    return out;
}

} // namespace tactix
