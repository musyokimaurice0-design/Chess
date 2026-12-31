#include "nnue.h"
#include <fstream>
#include <cstring>
#include <algorithm>

namespace tactix {

namespace {
    NNUENetwork g_net;
    bool g_loaded = false;
    std::string g_path = "<builtin-distilled>";

    uint64_t fnv1a(const uint8_t* data, size_t len) {
        uint64_t h = 14695981039346656037ULL;
        for (size_t i = 0; i < len; ++i) {
            h ^= data[i];
            h *= 1099511628211ULL;
        }
        return h;
    }

    uint64_t net_checksum(const NNUENetwork& n) {
        size_t len = sizeof(NNUENetwork) - sizeof(uint64_t);
        return fnv1a(reinterpret_cast<const uint8_t*>(&n), len);
    }

    inline int feature_index(Color perspective, Color piece_color, PieceType pt, Square sq) {
        int rel_color = (piece_color == perspective) ? 0 : 1;
        int rel_sq = (perspective == WHITE) ? sq : flip_rank(sq);
        return rel_color * 384 + (pt - 1) * 64 + rel_sq;
    }

    inline int32_t crelu(int32_t x) {
        return std::clamp(x, 0, NNUE_QA);
    }
}

void nnue::init_default() {
    g_net = NNUENetwork{};
    g_net.magic[0] = 'T'; g_net.magic[1] = 'X'; g_net.magic[2] = 'N'; g_net.magic[3] = 'N';
    g_net.version = 1;
    g_net.input_size = NNUE_INPUTS;
    g_net.hidden_size = NNUE_HIDDEN;

    // Classical-distilled initialization:
    // Neuron 0..5 encode positive piece material + simple centrality for us (0..5)
    // Neuron 6..11 encode negative piece material for enemy (6..11)
    // Remaining neurons stay gentle zero/small symmetry-breaking weights ready for gradient fine-tuning.
    constexpr int16_t MAT_CP[6] = { 100, 325, 340, 500, 975, 0 }; // P,N,B,R,Q,K

    for (int i = 0; i < NNUE_HIDDEN; ++i) {
        g_net.ft_bias[i] = 0;
        g_net.out_weights[i] = 0;
        g_net.out_weights[NNUE_HIDDEN + i] = 0;
    }

    for (int pt = 0; pt < 5; ++pt) {
        int h_own = pt;        // tracks own piece count * centrality
        int h_opp = pt + 6;    // tracks enemy piece count * centrality

        // Base bias so ClippedReLU stays in linear positive region for counts 0..9
        g_net.ft_bias[h_own] = 0;
        g_net.ft_bias[h_opp] = 0;

        for (int s = 0; s < 64; ++s) {
            int f = file_of(Square(s));
            int r = rank_of(Square(s));
            int center_bonus = 6 - (std::abs(f * 2 - 7) + std::abs(r * 2 - 7)) / 2;
            int advance_bonus = (pt == 0) ? r * 2 : 0; // pawns advance

            int feat_own = pt * 64 + s;           // rel_color=0
            int feat_opp = 384 + pt * 64 + s;     // rel_color=1

            // Scale so 1 pawn ≈ 12 in hidden activation, max ~250
            int w_val = std::clamp((MAT_CP[pt] / 12) + center_bonus / 2 + advance_bonus / 2, 4, 240);
            if (pt == 0) w_val = std::clamp(12 + r * 2 + center_bonus / 3, 8, 40);
            if (pt == 4) w_val = std::clamp(88 + center_bonus / 2, 80, 110);

            g_net.ft_weights[feat_own * NNUE_HIDDEN + h_own] = static_cast<int16_t>(w_val);
            g_net.ft_weights[feat_opp * NNUE_HIDDEN + h_opp] = static_cast<int16_t>(w_val);
        }

        // Output weights combine side-to-move vs opponent perspective
        g_net.out_weights[h_own] = 16;                  // + for our pieces
        g_net.out_weights[h_opp] = -16;                 // - for enemy pieces (in our accumulator)
        g_net.out_weights[NNUE_HIDDEN + h_own] = -16;   // - for opponent's pieces
        g_net.out_weights[NNUE_HIDDEN + h_opp] = 16;    // + for our pieces (in opp accumulator)
    }

    g_net.out_bias = 0;
    g_net.checksum = net_checksum(g_net);
    g_loaded = true;
    g_path = "<builtin-distilled>";
}

bool nnue::is_loaded() { return g_loaded; }
std::string nnue::loaded_path() { return g_path; }
const NNUENetwork& nnue::network() { return g_net; }

Score nnue::evaluate(const Board& board) {
    if (!g_loaded) init_default();

    int32_t acc_us[NNUE_HIDDEN];
    int32_t acc_them[NNUE_HIDDEN];
    for (int i = 0; i < NNUE_HIDDEN; ++i) {
        acc_us[i] = g_net.ft_bias[i];
        acc_them[i] = g_net.ft_bias[i];
    }

    Color us = board.side();
    Color them = ~us;
    Bitboard occ = board.occupied();
    while (occ) {
        Square s = pop_lsb(occ);
        Piece p = board.piece_on(s);
        Color pc = color_of(p);
        PieceType pt = type_of(p);

        int idx_us = feature_index(us, pc, pt, s);
        int idx_them = feature_index(them, pc, pt, s);
        const int16_t* w_us = &g_net.ft_weights[idx_us * NNUE_HIDDEN];
        const int16_t* w_them = &g_net.ft_weights[idx_them * NNUE_HIDDEN];

        for (int h = 0; h < NNUE_HIDDEN; ++h) {
            acc_us[h] += w_us[h];
            acc_them[h] += w_them[h];
        }
    }

    int32_t sum = g_net.out_bias;
    for (int h = 0; h < NNUE_HIDDEN; ++h) {
        sum += crelu(acc_us[h]) * g_net.out_weights[h];
        sum += crelu(acc_them[h]) * g_net.out_weights[NNUE_HIDDEN + h];
    }

    // Normalize back to centipawns
    return static_cast<Score>((sum * NNUE_SCALE) / (NNUE_QA * 4));
}

bool nnue::save(const std::string& path, std::string& err) {
    if (!g_loaded) init_default();
    g_net.checksum = net_checksum(g_net);
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        err = "Could not open .nnue path for writing: " + path;
        return false;
    }
    out.write(reinterpret_cast<const char*>(&g_net), sizeof(NNUENetwork));
    if (!out.good()) {
        err = "Failed writing .nnue file: " + path;
        return false;
    }
    return true;
}

bool nnue::load(const std::string& path, std::string& err) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        err = "Could not open .nnue file: " + path;
        return false;
    }
    NNUENetwork tmp{};
    in.read(reinterpret_cast<char*>(&tmp), sizeof(NNUENetwork));
    if (in.gcount() != static_cast<std::streamsize>(sizeof(NNUENetwork))) {
        err = "Invalid .nnue file size (expected " + std::to_string(sizeof(NNUENetwork)) + " bytes)";
        return false;
    }
    if (std::memcmp(tmp.magic, "TXNN", 4) != 0) {
        err = "Invalid .nnue magic header (expected TXNN)";
        return false;
    }
    if (tmp.version != 1 || tmp.input_size != NNUE_INPUTS || tmp.hidden_size != NNUE_HIDDEN) {
        err = "Incompatible .nnue network dimensions or version";
        return false;
    }
    if (tmp.checksum != net_checksum(tmp)) {
        err = ".nnue checksum mismatch (file corrupted)";
        return false;
    }
    g_net = tmp;
    g_loaded = true;
    g_path = path;
    return true;
}

} // namespace tactix
