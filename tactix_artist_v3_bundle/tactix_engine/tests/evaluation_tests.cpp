#include "board.h"
#include "evaluate.h"
#include "endgame.h"
#include "personality.h"
#include <iostream>
#include <cstdlib>

using namespace tactix;

namespace {
    int passed = 0, failed = 0;
    void check(bool cond, const char* msg) {
        if (cond) { std::cout << "  [PASS] " << msg << "\n"; passed++; }
        else      { std::cout << "  [FAIL] " << msg << "\n"; failed++; }
    }
}

bool run_evaluation_tests() {
    passed = failed = 0;
    std::cout << "=== Evaluation, Endgame & Personality Tests ===\n";

    // Startpos near 0 (only small tempo bonus)
    Board start(START_FEN);
    Score s0 = eval::evaluate(start);
    check(std::abs(s0) <= 30, "Start position evaluation close to equal (tempo only)");

    // Material advantage: White up a Queen
    Board up_q("rnb1kbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    check(eval::evaluate(up_q) > 850, "Extra queen evaluates strongly positive");

    // Material advantage: White up a Rook, Black to move => negative
    Board b_down_r("rnbqkbn1/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR b KQq - 0 1");
    check(eval::evaluate(b_down_r) < -400, "Side-to-move perspective correct (down rook < -400)");

    // Passed pawn bonus
    Board passed_w("4k3/8/8/3P4/8/8/8/4K3 w - - 0 1");
    Board passed_adv("4k3/3P4/8/8/8/8/8/4K3 w - - 0 1");
    check(eval::evaluate(passed_adv) > eval::evaluate(passed_w) + 80, "Advanced passed pawn scores higher");

    // Specialized endgame KQK
    Board kqk("k7/8/8/8/8/8/3Q4/3K4 w - - 0 1");
    Score kqk_score = 0;
    check(endgame::evaluate_specialized(kqk, kqk_score) && kqk_score > 1000, "KQK specialized endgame detected");

    // Opposite-colored bishop scaling
    Board ocb("8/4k3/8/4b3/3P4/3B4/4K3/8 w - - 0 1");
    check(endgame::scale_factor(ocb, WHITE) < 64, "Opposite-colored bishops endgame scaled down");

    // Personality configs all present
    for (int i = 0; i < static_cast<int>(PersonalityType::COUNT); ++i) {
        const auto& cfg = personality::get(PersonalityType(i));
        check(!cfg.name.empty() && !cfg.description.empty(), cfg.name.c_str());
    }

    // Personality differentiates attacking vs defensive king-attack scoring
    Board attack_pos("r1b2rk1/pppp1ppp/2n5/4p1Nq/2B1P3/8/PPPP1PPP/RNBQ1RK1 w - - 0 1");
    Score agg = eval::evaluate(attack_pos, PersonalityType::AGGRESSIVE_ATTACKER);
    Score def = eval::evaluate(attack_pos, PersonalityType::DEFENSIVE_GENIUS);
    check(agg != def, "Different personalities produce distinct evaluations");

    std::cout << "  Result: " << passed << " passed, " << failed << " failed\n\n";
    return failed == 0;
}
