#include "uci.h"
#include "movegen.h"
#include "evaluate.h"
#include "weights.h"
#include "nnue.h"
#include <iostream>
#include <sstream>
#include <vector>

namespace tactix {

UCI::UCI() : board(START_FEN) {}

void UCI::handle_uci(std::string& out) {
    std::ostringstream ss;
    ss << "id name Tactix Artist 3.0\n";
    ss << "id author Tactix Engine Project\n";
    ss << "option name Hash type spin default 64 min 1 max 2048\n";
    ss << "option name Threads type spin default 1 min 1 max 16\n";
    ss << "option name MultiPV type spin default 1 min 1 max 10\n";
    ss << "option name Move Overhead type spin default 20 min 0 max 5000\n";
    ss << "option name Playing Personality type combo default Universal"
       << " var Universal"
       << " var Aggressive Attacker"
       << " var Brilliant Sacrificer"
       << " var Tactical Trickster"
       << " var Positional Master"
       << " var Defensive Genius"
       << " var Chaos Mode"
       << " var Endgame Specialist\n";
    ss << "option name Skill Mode type combo default Universal"
       << " var Universal"
       << " var Aggressive Attacker"
       << " var Brilliant Sacrificer"
       << " var Tactical Trickster"
       << " var Positional Master"
       << " var Defensive Genius"
       << " var Chaos Mode"
       << " var Endgame Specialist\n";
    ss << "option name Sacrifice Sensitivity type spin default 50 min 0 max 100\n";
    ss << "option name Tactical Search type check default true\n";
    ss << "option name Maximum Depth type spin default 64 min 1 max 64\n";
    ss << "option name Analysis Mode type check default false\n";
    // Module 16 & 17 controls
    ss << "option name Advanced Intelligence type check default true\n";
    ss << "option name Quiet Move Search type check default true\n";
    ss << "option name Zwischenzug Detection type check default true\n";
    ss << "option name Sacrifice Intelligence type check default true\n";
    ss << "option name Counter-Sacrifice Analysis type check default true\n";
    ss << "option name Brilliance Detection type check default true\n";
    ss << "option name Practical Difficulty Evaluation type check default true\n";
    ss << "option name Trap Detection type check default true\n";
    ss << "option name Fortress Detection type check default true\n";
    ss << "option name Prophylactic Search type check default true\n";
    ss << "option name Initiative Tracking type check default true\n";
    ss << "option name Adaptive Opponent type check default false\n";
    ss << "option name Analysis Intensity type combo default MEDIUM var LOW var MEDIUM var HIGH var EXTREME\n";
    ss << "option name Opponent Mode type combo default PURE STRENGTH var PURE STRENGTH var PRACTICAL EXPLOITATION var ADAPTIVE PERSONALITY\n";
    ss << "option name Reset Opponent Profile type button\n";
    ss << "option name Weights File type string default <empty>\n";
    ss << "option name EvalFile type string default tactix_v2.nnue\n";
    ss << "option name Use NNUE type check default false\n";
    ss << "option name Artist Mode type check default true\n";
    ss << "option name Creativity Window type spin default 45 min 0 max 120\n";
    ss << "option name Sacrifice Hunger type spin default 80 min 0 max 100\n";
    ss << "option name Prefer Underpromotions type check default true\n";
    ss << "option name Sharp Openings type check default true\n";
    ss << "option name Quiet Brilliance type check default true\n";
    ss << "option name Log Creative Moves type check default true\n";
    ss << "uciok\n";
    out += ss.str();
}

void UCI::handle_setoption(const std::string& line) {
    std::istringstream ss(line);
    std::string tok, name, value;
    ss >> tok; // setoption
    while (ss >> tok && tok != "name") {}
    while (ss >> tok && tok != "value") {
        if (!name.empty()) name += " ";
        name += tok;
    }
    while (ss >> tok) {
        if (!value.empty()) value += " ";
        value += tok;
    }

    auto as_bool = [&](const std::string& v) { return v == "true" || v == "1" || v == "ON" || v == "on"; };
    auto& opts = engine.options();

    if (name == "Hash") engine.resize_hash(std::stoi(value));
    else if (name == "Threads") opts.threads = std::clamp(std::stoi(value), 1, 16);
    else if (name == "MultiPV") current_multipv = std::clamp(std::stoi(value), 1, 10);
    else if (name == "Move Overhead") opts.move_overhead_ms = std::clamp(std::stoi(value), 0, 5000);
    else if (name == "Playing Personality" || name == "Skill Mode") opts.personality = personality::from_string(value);
    else if (name == "Sacrifice Sensitivity") opts.sacrifice_sensitivity = std::clamp(std::stoi(value), 0, 100);
    else if (name == "Tactical Search") opts.tactical_search = as_bool(value);
    else if (name == "Maximum Depth") opts.max_depth_limit = std::clamp(std::stoi(value), 1, 64);
    else if (name == "Analysis Mode") opts.analysis_mode = as_bool(value);
    else if (name == "Advanced Intelligence") intel_cfg.enabled = as_bool(value);
    else if (name == "Quiet Move Search") intel_cfg.quiet_move_search = as_bool(value);
    else if (name == "Zwischenzug Detection") intel_cfg.zwischenzug_detection = as_bool(value);
    else if (name == "Sacrifice Intelligence") intel_cfg.sacrifice_intelligence = as_bool(value);
    else if (name == "Counter-Sacrifice Analysis") intel_cfg.counter_sacrifice_analysis = as_bool(value);
    else if (name == "Brilliance Detection") intel_cfg.brilliance_detection = as_bool(value);
    else if (name == "Practical Difficulty Evaluation") intel_cfg.practical_difficulty = as_bool(value);
    else if (name == "Trap Detection") intel_cfg.trap_detection = as_bool(value);
    else if (name == "Fortress Detection") intel_cfg.fortress_detection = as_bool(value);
    else if (name == "Prophylactic Search") intel_cfg.prophylactic_search = as_bool(value);
    else if (name == "Initiative Tracking") intel_cfg.initiative_tracking = as_bool(value);
    else if (name == "Adaptive Opponent") intel_cfg.adaptive_opponent = as_bool(value);
    else if (name == "Analysis Intensity") intensity = intelligence::intensity_from_string(value);
    else if (name == "Opponent Mode") opp_profile.mode = intelligence::opponent_mode_from_string(value);
    else if (name == "Reset Opponent Profile") opp_profile.reset();
    else if (name == "Weights File" && !value.empty() && value != "<empty>") {
        TactixWeights w;
        std::string err;
        weights::load_from_file(value, w, err);
    } else if (name == "EvalFile" && !value.empty() && value != "<empty>") {
        std::string err;
        nnue::load(value, err);
    } else if (name == "Use NNUE") {
        eval::set_use_nnue(as_bool(value));
    } else if (name == "Artist Mode") { opts.artist_mode = as_bool(value); }
    else if (name == "Creativity Window") { opts.creativity_window = std::clamp(std::stoi(value), 0, 120); }
    else if (name == "Sacrifice Hunger") { opts.sacrifice_hunger = std::clamp(std::stoi(value), 0, 100); }
    else if (name == "Prefer Underpromotions") { opts.prefer_underpromotions = as_bool(value); }
    else if (name == "Sharp Openings") { opts.sharp_openings = as_bool(value); }
    else if (name == "Quiet Brilliance") { opts.quiet_brilliance = as_bool(value); }
    else if (name == "Log Creative Moves") { opts.log_creative_moves = as_bool(value); }
}

void UCI::handle_position(const std::string& line) {
    std::istringstream ss(line);
    std::string tok;
    ss >> tok; // position
    ss >> tok;
    if (tok == "startpos") {
        board.set_fen(START_FEN);
        ss >> tok; // optional "moves"
    } else if (tok == "fen") {
        std::string fen;
        while (ss >> tok && tok != "moves") {
            if (!fen.empty()) fen += " ";
            fen += tok;
        }
        board.set_fen(fen);
    }
    if (tok == "moves") {
        UndoInfo u;
        while (ss >> tok) {
            Move m = board.uci_to_move(tok);
            if (m.is_ok()) board.make_move(m, u);
        }
    }
}

void UCI::handle_go(const std::string& line, std::string& out, bool emit_stdout) {
    std::istringstream ss(line);
    std::string tok;
    ss >> tok; // go

    SearchLimits limits;
    limits.multipv = current_multipv;
    limits.max_depth = engine.options().max_depth_limit;

    while (ss >> tok) {
        if (tok == "depth") ss >> limits.max_depth;
        else if (tok == "movetime") ss >> limits.movetime_ms;
        else if (tok == "wtime") ss >> limits.wtime_ms;
        else if (tok == "btime") ss >> limits.btime_ms;
        else if (tok == "winc") ss >> limits.winc_ms;
        else if (tok == "binc") ss >> limits.binc_ms;
        else if (tok == "movestogo") ss >> limits.movestogo;
        else if (tok == "nodes") ss >> limits.max_nodes;
        else if (tok == "multipv") ss >> limits.multipv;
        else if (tok == "infinite") limits.infinite = true;
        else if (tok == "ponder") limits.ponder = true;
    }

    auto cb = [&](const std::string& info_line) {
        if (emit_stdout) std::cout << info_line << std::endl;
        else out += info_line + "\n";
    };

    SearchResult res = engine.search(board, limits, cb);
    std::string best = "bestmove " + res.best_move.to_uci();
    if (res.ponder_move.is_ok()) best += " ponder " + res.ponder_move.to_uci();
    best += "\n";

    if (emit_stdout) std::cout << best << std::flush;
    else out += best;
}

void UCI::handle_bench(std::string& out) {
    const char* fens[] = {
        START_FEN,
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4",
        "r2q1rk1/pp2ppbp/2np1np1/8/3PP3/2N1BP2/PPPQ2PP/2KR1B1R w - - 0 10",
        "r1b2rk1/2q1bppp/p2p1n2/np2p3/3PP3/2N2N1P/PPB2PP1/R1BQR1K1 w - - 0 13"
    };
    uint64_t total_nodes = 0;
    int64_t total_ms = 0;
    SearchLimits lim;
    lim.max_depth = 6;
    lim.multipv = 1;

    Board b;
    for (const char* fen : fens) {
        b.set_fen(fen);
        engine.clear_hash();
        SearchResult r = engine.search(b, lim);
        total_nodes += r.nodes;
        total_ms += r.time_ms;
    }
    uint64_t nps = total_ms > 0 ? (total_nodes * 1000ULL) / static_cast<uint64_t>(total_ms) : total_nodes;
    std::ostringstream ss;
    ss << "Bench (6 positions, depth 6): " << total_nodes << " nodes in " << total_ms
       << " ms (" << nps << " nps)\n";
    out += ss.str();
}

void UCI::handle_analyze(const std::string& line, std::string& out) {
    std::istringstream ss(line);
    std::string tok;
    ss >> tok; // analyze
    int depth = 7;
    int multipv = 5;
    while (ss >> tok) {
        if (tok == "depth") ss >> depth;
        else if (tok == "multipv") ss >> multipv;
    }
    SearchLimits lim;
    lim.max_depth = depth;
    lim.multipv = multipv;
    SearchResult res = engine.search(board, lim);
    out += SearchEngine::export_analysis_json(board, res, engine.options().personality) + "\n";
}

void UCI::handle_intelligence(const std::string& line, std::string& out) {
    std::istringstream ss(line);
    std::string tok;
    ss >> tok; // intelligence
    int depth = 6;
    int multipv = 5;
    while (ss >> tok) {
        if (tok == "depth") ss >> depth;
        else if (tok == "multipv") ss >> multipv;
    }
    IntelligenceLabReport rep = intelligence::run_intelligence_lab(
        board, engine, depth, multipv, intel_cfg, intensity, opp_profile
    );
    out += intelligence::export_lab_json(rep) + "\n";
}

void UCI::handle_export_weights(const std::string& line, std::string& out) {
    std::istringstream ss(line);
    std::string tok, path;
    ss >> tok >> path;
    if (path.empty()) path = "tactix_weights.txw";
    std::string err;
    if (weights::save_to_file(path, weights::current(), err)) {
        out += "weights exported: " + path + "\n";
    } else {
        out += "error: " + err + "\n";
    }
}

void UCI::handle_load_weights(const std::string& line, std::string& out) {
    std::istringstream ss(line);
    std::string tok, path;
    ss >> tok >> path;
    if (path.empty()) {
        out += "error: missing path\n";
        return;
    }
    TactixWeights w;
    std::string err;
    if (weights::load_from_file(path, w, err)) {
        out += "weights loaded: " + path + "\n";
    } else {
        out += "error: " + err + "\n";
    }
}

void UCI::execute_command(const std::string& line, std::string& response_out) {
    std::istringstream ss(line);
    std::string cmd;
    ss >> cmd;
    if (cmd.empty()) return;

    if (cmd == "uci") handle_uci(response_out);
    else if (cmd == "isready") response_out += "readyok\n";
    else if (cmd == "ucinewgame") { engine.new_game(); board.set_fen(START_FEN); }
    else if (cmd == "setoption") handle_setoption(line);
    else if (cmd == "position") handle_position(line);
    else if (cmd == "go") handle_go(line, response_out, false);
    else if (cmd == "stop") engine.stop();
    else if (cmd == "ponderhit") {}
    else if (cmd == "d") response_out += board.pretty();
    else if (cmd == "eval") {
        EvalBreakdown bd = eval::evaluate_detailed(board, engine.options().personality);
        std::ostringstream o;
        o << "eval " << bd.total << " cp (mat=" << bd.material
          << ", mob=" << bd.mobility << ", pawn=" << bd.pawn_structure
          << ", pass=" << bd.passed_pawns << ", ksafe=" << bd.king_safety
          << ", katt=" << bd.king_attack << ", phase=" << bd.phase << ")\n";
        response_out += o.str();
    } else if (cmd == "perft") {
        int d = 3;
        ss >> d;
        std::string div;
        movegen::perft_divide(board, d, div);
        response_out += div;
    } else if (cmd == "bench") handle_bench(response_out);
    else if (cmd == "analyze") handle_analyze(line, response_out);
    else if (cmd == "intelligence") handle_intelligence(line, response_out);
    else if (cmd == "exportweights") handle_export_weights(line, response_out);
    else if (cmd == "loadweights") handle_load_weights(line, response_out);
    else if (cmd == "exportnnue") {
        std::string p; ss >> p; if (p.empty()) p = "tactix_v2.nnue";
        std::string err;
        if (nnue::save(p, err)) response_out += "nnue exported: " + p + "\n";
        else response_out += "error: " + err + "\n";
    } else if (cmd == "loadnnue") {
        std::string p; ss >> p; std::string err;
        if (nnue::load(p, err)) response_out += "nnue loaded: " + p + "\n";
        else response_out += "error: " + err + "\n";
    }
}

void UCI::loop() {
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty()) continue;
        std::istringstream ss(line);
        std::string cmd;
        ss >> cmd;
        if (cmd == "quit") break;
        if (cmd == "go") {
            std::string dummy;
            handle_go(line, dummy, true);
        } else {
            std::string resp;
            execute_command(line, resp);
            if (!resp.empty()) std::cout << resp << std::flush;
        }
    }
}

} // namespace tactix
