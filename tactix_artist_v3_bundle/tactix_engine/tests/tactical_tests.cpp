#include "board.h"
#include "search.h"
#include "tactical.h"
#include <iostream>

using namespace tactix;

namespace {
    int passed = 0, failed = 0;
    void check(bool cond, const char* msg) {
        if (cond) { std::cout << "  [PASS] " << msg << "\n"; passed++; }
        else      { std::cout << "  [FAIL] " << msg << "\n"; failed++; }
    }
}

bool run_tactical_tests() {
    passed = failed = 0;
    std::cout << "=== Tactical Search & Tricky Move Detector Tests ===\n";

    SearchEngine eng;
    SearchLimits lim;
    lim.max_depth = 6;
    lim.multipv = 1;

    // 1. Mate in 1 (Scholar's Mate)
    Board m1("r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4");
    SearchResult r1 = eng.search(m1, lim);
    check(r1.best_move == m1.uci_to_move("h5f7"), "Finds mate in 1 (Qxf7#)");

    // 2. Mate in 2 (Back-rank)
    Board m2("6k1/5ppp/8/8/8/8/5PPP/R3R1K1 w - - 0 1");
    SearchResult r2 = eng.search(m2, lim);
    check(is_mate_score(r2.best_score) && r2.best_score > 0, "Finds forced back-rank mate");

    // 3. Knight royal fork detection
    Board fork("4k3/8/8/3q4/8/2N5/8/4K3 w - - 0 1");
    Move nc7 = fork.uci_to_move("c3d5"); // direct capture; test real fork:
    Board rfork("4k3/8/8/3q4/8/4N3/8/4K3 w - - 0 1");
    Board kfork("4k3/8/8/8/8/1N6/8/4K3 w - - 0 1");
    Board real_fork("r3k3/8/8/8/4N3/8/8/4K3 w - - 0 1");
    Move nf6 = real_fork.uci_to_move("e4d6"); // checks king, attacks nothing else. Put Rook on b8:
    Board royal_fork("4k3/8/8/8/4N3/8/8/4K2r b - - 0 1");
    // Exact royal fork: White N on e4, Black K on e8, Q on d7 -> Nf6+!
    Board rf("4k3/3q4/8/8/4N3/8/8/4K3 w - - 0 1");
    Move fork_move = rf.uci_to_move("e4f6");
    TacticalReport tr = tactical::analyze_move(rf, fork_move, -500, 900, true);
    check(tr.creates_fork && tr.gives_check && tr.is_tricky, "Tricky Move Detector identifies royal fork (Nf6+)");

    // 4. Pin detection
    Board pin("4k3/8/8/8/8/8/4r3/R3K3 w - - 0 1");
    Move ra8 = pin.uci_to_move("a1a8"); // check
    Board pin2("4k3/4r3/8/8/8/8/8/4K2B w - - 0 1");
    Board pin3("4k3/4r3/8/8/8/2B5/8/4K3 w - - 0 1");
    Move bd2 = pin3.uci_to_move("c3d4"); // not pin. Rook pin: White R a1->e1 pins Re7 to Ke8
    Board rpin("4k3/4r3/8/8/8/8/8/R3K3 w - - 0 1");
    // Wait Ke1 blocks. Move White K to g1:
    Board rpin2("4k3/4r3/8/8/8/8/8/R5K1 w - - 0 1");
    Move re1 = rpin2.uci_to_move("a1e1");
    TacticalReport trp = tactical::analyze_move(rpin2, re1, 0, 150, true);
    check(trp.creates_pin || trp.gives_check, "Tricky Move Detector identifies pin/check motif");

    // 5. Multi-PV support (3, 5, 8)
    Board start(START_FEN);
    SearchLimits mpv;
    mpv.max_depth = 4;
    mpv.multipv = 5;
    SearchResult r5 = eng.search(start, mpv);
    check(r5.pvs.size() == 5, "Multi-PV returns 5 distinct variations");
    check(r5.pvs[0].score >= r5.pvs[1].score && r5.pvs[1].score >= r5.pvs[2].score,
          "Multi-PV lines sorted by score descending");

    (void)nc7; (void)nf6; (void)ra8; (void)bd2;
    std::cout << "  Result: " << passed << " passed, " << failed << " failed\n\n";
    return failed == 0;
}
