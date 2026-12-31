#include "board.h"
#include "search.h"
#include "intelligence.h"
#include "weights.h"
#include "nnue.h"
#include "uci.h"
#include <iostream>
#include <string>

using namespace tactix;

namespace {
    int passed = 0, failed = 0;
    void check(bool cond, const char* msg) {
        if (cond) { std::cout << "  [PASS] " << msg << "\n"; passed++; }
        else      { std::cout << "  [FAIL] " << msg << "\n"; failed++; }
    }
}

bool run_intelligence_tests() {
    passed = failed = 0;
    std::cout << "=== Tactix 2.0 Advanced Intelligence & Weights Tests ===\n";

    SearchEngine eng;
    IntelligenceConfig cfg;
    OpponentProfile opp;

    // 1. Fortress detection (opposite-colored bishops + locked pawns)
    Board fort("8/3k4/3p4/3Pp3/4P3/5b2/3B4/3K4 w - - 0 1");
    FortressReport fr = intelligence::detect_fortress(fort);
    check(fr.is_fortress_candidate && fr.draw_tendency >= 50, "Fortress detector identifies OCB locked pawn fortress");

    // 2. Material imbalance detection (Two minor pieces vs Rook)
    Board imb("4k3/8/8/8/8/2N1B3/8/4K2r w - - 0 1");
    MaterialImbalanceReport mr = intelligence::evaluate_material_imbalance(imb);
    check(mr.pattern.find("Two minor pieces vs rook") != std::string::npos, "Material imbalance identifies 2 minors vs R");

    // 3. Attack momentum on exposed mating position
    Board back_rank("r5k1/5ppp/8/8/8/4Q3/5PPP/4R1K1 w - - 0 1");
    AttackMomentumReport am = intelligence::evaluate_attack_momentum(back_rank, WHITE);
    check(am.score >= 40 && am.active_attackers >= 1, "Attack momentum scores active attacking pressure");

    // 4. Intelligence Lab full specialist run (Module 14 & 15)
    IntelligenceLabReport lab = intelligence::run_intelligence_lab(
        back_rank, eng, 6, 5, cfg, AnalysisIntensity::MEDIUM, opp
    );
    check(lab.best_objective_idx == 0 && lab.candidates.size() >= 2, "Intelligence Lab returns authoritative Multi-PV candidates");
    check(lab.best_sacrifice_idx >= 0, "Intelligence Lab identifies Qe8+ sacrifice specialist pick");
    check(lab.candidates[lab.best_sacrifice_idx].brilliance.index >= 70 &&
          lab.candidates[lab.best_sacrifice_idx].brilliance.objectively_sound,
          "Brilliance Index 2.0 rates Qe8+ >= 70 and objectively sound");

    // 5. Brilliance Index 2.0 rejects unsound move
    PVLine bad_line;
    bad_line.rank = 2;
    bad_line.score = -600;
    bad_line.sacrifice.is_sacrifice = true;
    bad_line.sacrifice.classification = SacrificeClass::BLUNDER;
    BrillianceReport br_bad = intelligence::compute_brilliance_index(
        back_rank, bad_line, 500, 100, 50, {"sacrifice"}, false, false
    );
    check(br_bad.index <= 30 && !br_bad.objectively_sound, "Brilliance Index 2.0 penalizes unsound blunder sacrifices");

    // 6. Adaptive Opponent reset & modes
    opp.tactical_oversights = 5;
    opp.mode = OpponentMode::ADAPTIVE_PERSONALITY;
    check(opp.summary().find("oversights=5") != std::string::npos, "OpponentProfile tracks tendencies");
    opp.reset();
    check(opp.tactical_oversights == 0, "OpponentProfile reset clears tendencies");

    // 7. Global Advanced Intelligence switch OFF works cleanly
    IntelligenceConfig off_cfg;
    off_cfg.enabled = false;
    IntelligenceLabReport off_lab = intelligence::run_intelligence_lab(
        back_rank, eng, 4, 3, off_cfg, AnalysisIntensity::LOW, opp
    );
    check(off_lab.decision_note.find("disabled") != std::string::npos, "Global Advanced Intelligence OFF switch respected");

    // 8. Portable .txw weights export/load round-trip & corruption check
    std::string tmp_path = "/tmp/tactix_test_weights.txw";
    std::string err;
    TactixWeights w_orig = weights::current();
    w_orig.bishop_pair_eg = 58;
    check(weights::save_to_file(tmp_path, w_orig, err), "Export .txw weights file succeeds");
    TactixWeights w_loaded{};
    check(weights::load_from_file(tmp_path, w_loaded, err) && w_loaded.bishop_pair_eg == 58,
          "Load .txw weights file round-trip matches checksum & values");

    // 9. UCI exposes new intelligence commands & options
    UCI uci;
    std::string out;
    uci.execute_command("uci", out);
    check(out.find("Tactix Artist 3.0") != std::string::npos &&
          out.find("Advanced Intelligence") != std::string::npos &&
          out.find("Brilliance Detection") != std::string::npos &&
          out.find("Weights File") != std::string::npos,
          "UCI advertises Tactix 2.0 intelligence options & Weights File");

    out.clear();
    uci.execute_command("intelligence depth 4 multipv 3", out);
    check(out.find("\"practical_difficulty\"") != std::string::npos &&
          out.find("\"attack_momentum\"") != std::string::npos &&
          out.find("\"brilliance_index\"") != std::string::npos,
          "intelligence command exports full Chess Intelligence Lab JSON");

    // 10. Real quantized NNUE (.nnue) export, load, checksum & eval sanity
    nnue::init_default();
    Board nn_start(START_FEN);
    Board nn_upq("rnb1kbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    check(std::abs(nnue::evaluate(nn_start)) <= 10, "NNUE start position evaluates near 0");
    check(nnue::evaluate(nn_upq) > 200, "NNUE recognizes extra queen strongly positive");
    std::string nnue_tmp = "/tmp/tactix_test.nnue";
    check(nnue::save(nnue_tmp, err), "Export .nnue file succeeds");
    check(nnue::load(nnue_tmp, err), "Load .nnue file round-trip passes TXNN checksum");

    std::cout << "  Result: " << passed << " passed, " << failed << " failed\n\n";
    return failed == 0;
}
