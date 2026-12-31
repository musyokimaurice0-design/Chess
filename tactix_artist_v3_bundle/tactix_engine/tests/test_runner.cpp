#include "bitboard.h"
#include "zobrist.h"
#include <iostream>

bool run_perft_tests();
bool run_evaluation_tests();
bool run_sacrifice_tests();
bool run_tactical_tests();
bool run_uci_tests();
bool run_intelligence_tests();
bool run_artist_tests();

int main() {
    tactix::bitboards::init();
    tactix::zobrist::init();

    bool ok = true;
    ok &= run_perft_tests();
    ok &= run_evaluation_tests();
    ok &= run_sacrifice_tests();
    ok &= run_tactical_tests();
    ok &= run_uci_tests();
    ok &= run_intelligence_tests();
    ok &= run_artist_tests();

    if (ok) {
        std::cout << "ALL TEST SUITES PASSED!\n";
        return 0;
    } else {
        std::cout << "SOME TESTS FAILED.\n";
        return 1;
    }
}
