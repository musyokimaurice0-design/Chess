#ifndef TACTIX_UCI_H
#define TACTIX_UCI_H

#include "board.h"
#include "search.h"
#include "intelligence.h"
#include <string>

namespace tactix {

class UCI {
public:
    UCI();
    void loop();
    void execute_command(const std::string& line, std::string& response_out);

private:
    Board board;
    SearchEngine engine;
    IntelligenceConfig intel_cfg;
    AnalysisIntensity intensity = AnalysisIntensity::MEDIUM;
    OpponentProfile opp_profile;
    int current_multipv = 1;

    void handle_uci(std::string& out);
    void handle_setoption(const std::string& line);
    void handle_position(const std::string& line);
    void handle_go(const std::string& line, std::string& out, bool emit_stdout);
    void handle_bench(std::string& out);
    void handle_analyze(const std::string& line, std::string& out);
    void handle_intelligence(const std::string& line, std::string& out);
    void handle_export_weights(const std::string& line, std::string& out);
    void handle_load_weights(const std::string& line, std::string& out);
};

} // namespace tactix

#endif // TACTIX_UCI_H
