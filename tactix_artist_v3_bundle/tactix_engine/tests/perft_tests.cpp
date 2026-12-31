#include "board.h"
#include "movegen.h"
#include <iostream>
#include <string>

using namespace tactix;

namespace {
    int passed = 0, failed = 0;
    void check_perft(const char* name, const char* fen, int depth, uint64_t expected) {
        Board b(fen);
        uint64_t got = movegen::perft(b, depth);
        if (got == expected && b.verify_consistency()) {
            std::cout << "  [PASS] " << name << " d" << depth << " = " << got << "\n";
            passed++;
        } else {
            std::cout << "  [FAIL] " << name << " d" << depth << " expected=" << expected
                      << " got=" << got << " consistent=" << b.verify_consistency() << "\n";
            failed++;
        }
    }
}

bool run_perft_tests() {
    passed = failed = 0;
    std::cout << "=== Perft & Move Generation Tests ===\n";

    // Start position
    check_perft("Startpos", START_FEN, 1, 20);
    check_perft("Startpos", START_FEN, 2, 400);
    check_perft("Startpos", START_FEN, 3, 8902);
    check_perft("Startpos", START_FEN, 4, 197281);

    // Kiwipete (complex castling, en passant, promotions, pins)
    const char* kiwipete = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";
    check_perft("Kiwipete", kiwipete, 1, 48);
    check_perft("Kiwipete", kiwipete, 2, 2039);
    check_perft("Kiwipete", kiwipete, 3, 97862);

    // Position 3 (endgame, en passant pin checks)
    const char* pos3 = "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1";
    check_perft("Pos3", pos3, 1, 14);
    check_perft("Pos3", pos3, 2, 191);
    check_perft("Pos3", pos3, 3, 2812);
    check_perft("Pos3", pos3, 4, 43238);

    // Position 4 (promotions, checks, castling)
    const char* pos4 = "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1";
    check_perft("Pos4", pos4, 1, 6);
    check_perft("Pos4", pos4, 2, 264);
    check_perft("Pos4", pos4, 3, 9467);

    // Position 5 (discovered checks, promotions)
    const char* pos5 = "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8";
    check_perft("Pos5", pos5, 1, 44);
    check_perft("Pos5", pos5, 2, 1486);
    check_perft("Pos5", pos5, 3, 62379);

    // FEN round-trip check
    Board f(kiwipete);
    if (f.to_fen() == kiwipete) {
        std::cout << "  [PASS] FEN round-trip (Kiwipete)\n";
        passed++;
    } else {
        std::cout << "  [FAIL] FEN round-trip got=" << f.to_fen() << "\n";
        failed++;
    }

    // Repetition & 50-move draw check
    Board rep(START_FEN);
    UndoInfo u1, u2, u3, u4, u5, u6, u7, u8;
    rep.make_move(rep.uci_to_move("g1f3"), u1);
    rep.make_move(rep.uci_to_move("g8f6"), u2);
    rep.make_move(rep.uci_to_move("f3g1"), u3);
    rep.make_move(rep.uci_to_move("f6g8"), u4);
    rep.make_move(rep.uci_to_move("g1f3"), u5);
    rep.make_move(rep.uci_to_move("g8f6"), u6);
    rep.make_move(rep.uci_to_move("f3g1"), u7);
    rep.make_move(rep.uci_to_move("f6g8"), u8);
    if (rep.is_repetition(3)) {
        std::cout << "  [PASS] Threefold repetition detection\n";
        passed++;
    } else {
        std::cout << "  [FAIL] Threefold repetition detection\n";
        failed++;
    }

    Board fifty("8/8/8/8/8/2k5/2R5/2K5 w - - 100 60");
    if (fifty.is_fifty_move_draw()) {
        std::cout << "  [PASS] Fifty-move rule detection\n";
        passed++;
    } else {
        std::cout << "  [FAIL] Fifty-move rule detection\n";
        failed++;
    }

    std::cout << "  Result: " << passed << " passed, " << failed << " failed\n\n";
    return failed == 0;
}
