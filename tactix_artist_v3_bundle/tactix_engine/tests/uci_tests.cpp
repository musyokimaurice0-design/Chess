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

bool run_uci_tests() {
    passed = failed = 0;
    std::cout << "=== UCI Protocol Integration Tests ===\n";

    UCI uci;
    std::string out;

    uci.execute_command("uci", out);
    check(out.find("id name Tactix") != std::string::npos && out.find("uciok") != std::string::npos,
          "uci command returns id name and uciok");
    check(out.find("Playing Personality") != std::string::npos && out.find("MultiPV") != std::string::npos,
          "uci advertises Playing Personality and MultiPV options");

    out.clear();
    uci.execute_command("isready", out);
    check(out.find("readyok") != std::string::npos, "isready returns readyok");

    out.clear();
    uci.execute_command("setoption name Playing Personality value Tactical Trickster", out);
    uci.execute_command("setoption name MultiPV value 3", out);
    uci.execute_command("setoption name Hash value 32", out);
    uci.execute_command("position startpos moves e2e4 e7e5 g1f3", out);
    uci.execute_command("go depth 4", out);
    check(out.find("multipv 3") != std::string::npos, "go outputs 3 Multi-PV lines");
    check(out.find("bestmove ") != std::string::npos, "go outputs valid bestmove");

    out.clear();
    uci.execute_command("analyze depth 4 multipv 3", out);
    check(out.find("\"pvs\"") != std::string::npos && out.find("\"sacrifice_message\"") != std::string::npos,
          "analyze outputs dashboard JSON payload");

    std::cout << "  Result: " << passed << " passed, " << failed << " failed\n\n";
    return failed == 0;
}
