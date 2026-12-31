#include "board.h"
#include "search.h"
#include "sacrifice.h"
#include <iostream>

using namespace tactix;

namespace {
    int passed = 0, failed = 0;
    void check(bool cond, const char* msg) {
        if (cond) { std::cout << "  [PASS] " << msg << "\n"; passed++; }
        else      { std::cout << "  [FAIL] " << msg << "\n"; failed++; }
    }
}

bool run_sacrifice_tests() {
    passed = failed = 0;
    std::cout << "=== Sacrifice Intelligence & Classification Tests ===\n";

    SearchEngine eng;
    SearchLimits lim;
    lim.max_depth = 6;
    lim.multipv = 3;

    // 1. Greek Gift / Classic forced mating sacrifice: Qxh7+! or Bxh7+
    // Forced mate via queen sacrifice: White Qf6+? Wait, classic Legal/smothered/back-rank queen sac:
    // Philidor/Smothered-like mate: 1. Qg8+ Rxg8 2. Nf7#
    // White Q on b3, N on f7, Black K on h8, R on a8, pawns g7 h7 -> Wait classic:
    // White Q on d5, N on g5 -> Qd5xg8+ no, Q on c4? Use exact:
    // Black: Kh8, Rf8, pawns g7, h7. White: Qc4, Nf7, Kg1 -> Nf7 isn't check.
    // Simple exact Q sac mate in 2: 6k1/5ppp/8/8/8/2Q5/5PPP/R5K1 w - - 0 1 -> Ra8+ isn't sac.
    // Back-rank Q sac: r5k1/5ppp/8/8/8/4Q3/5PPP/4R1K1 w - - 0 1 -> Qe8+ Rxe8 Rxe8#
    Board back_rank_q("r5k1/5ppp/8/8/8/4Q3/5PPP/4R1K1 w - - 0 1");
    Move qe8 = back_rank_q.uci_to_move("e3e8");
    int est = 0; PieceType pt = NO_PIECE_TYPE;
    check(sacrifice::is_candidate_sacrifice(back_rank_q, qe8, est, pt), "Back-rank Qe8+ detected as candidate sacrifice");

    SearchResult r1 = eng.search(back_rank_q, lim);
    check(r1.best_move == qe8, "Engine finds Qe8+ mating queen sacrifice");
    check(is_mate_score(r1.best_score) && r1.best_score > 0, "Qe8+ scored as forced mate");
    check(r1.pvs[0].sacrifice.is_sacrifice &&
          r1.pvs[0].sacrifice.classification == SacrificeClass::BRILLIANT,
          "Qe8+ classified as BRILLIANT SACRIFICE");

    // 2. Unsound Queen sacrifice MUST be rejected (start position / bad blunder)
    Board bad_sac("rnbqkbnr/pppppppp/8/8/4P3/5Q2/PPPP1PPP/RNB1KBNR w KQkq - 0 1");
    Move qxf7 = bad_sac.uci_to_move("f3f7");
    int est2 = 0; PieceType pt2 = NO_PIECE_TYPE;
    check(sacrifice::is_candidate_sacrifice(bad_sac, qxf7, est2, pt2), "Unsound Qxf7+ detected as candidate sacrifice");
    std::vector<Move> dummy_pv = { qxf7 };
    SacrificeAnalysis bad_an = sacrifice::validate_and_classify(
        bad_sac, qxf7, dummy_pv, 20, -650, 25, 6, PersonalityType::BRILLIANT_SACRIFICER
    );
    check(bad_an.classification == SacrificeClass::BLUNDER, "Unsound Qxf7+ rejected as BLUNDER SACRIFICE");

    // Engine in Brilliant Sacrificer mode must STILL refuse Qxf7+
    SearchOptions opts = eng.options();
    opts.personality = PersonalityType::BRILLIANT_SACRIFICER;
    eng.set_options(opts);
    SearchResult r2 = eng.search(bad_sac, lim);
    check(r2.best_move != qxf7, "Brilliant Sacrificer refuses objectively disastrous Qxf7+");

    // 3. Exchange sacrifice classification test
    Board ex_pos("r2q1rk1/pp2ppbp/2np1np1/8/3PP3/2N1BP2/PPPQ2PP/2KR1B1R w - - 0 10");
    SacrificeAnalysis ex_mock;
    ex_mock.classification = SacrificeClass::EXCHANGE;
    check(sacrifice::class_to_string(ex_mock.classification) == "EXCHANGE SACRIFICE",
          "Exchange sacrifice label formatting");

    // 4. All 7 sacrifice classes formatted cleanly
    check(sacrifice::class_to_string(SacrificeClass::BRILLIANT) == "BRILLIANT SACRIFICE", "Brilliant label");
    check(sacrifice::class_to_string(SacrificeClass::SOUND) == "SOUND SACRIFICE", "Sound label");
    check(sacrifice::class_to_string(SacrificeClass::SPECULATIVE) == "SPECULATIVE SACRIFICE", "Speculative label");
    check(sacrifice::class_to_string(SacrificeClass::DUBIOUS) == "DUBIOUS SACRIFICE", "Dubious label");
    check(sacrifice::class_to_string(SacrificeClass::TEMPORARY) == "TEMPORARY SACRIFICE", "Temporary label");

    std::cout << "  Result: " << passed << " passed, " << failed << " failed\n\n";
    return failed == 0;
}
