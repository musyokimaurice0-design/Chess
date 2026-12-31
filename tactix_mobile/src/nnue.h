#ifndef TACTIX_NNUE_H
#define TACTIX_NNUE_H

#include "board.h"
#include <cstdint>
#include <string>

namespace tactix {

// Compact, real quantized NNUE architecture (768 -> 64 -> 1)
// Features: 2 colors x 6 piece types x 64 squares = 768 sparse binary inputs (side-to-move perspective).
// Hidden layer: 64 neurons, INT16 weights + biases, ClippedReLU [0, QA].
// Output layer: 1 neuron, INT16 weights + INT32 bias, scaled to centipawns.
constexpr int NNUE_INPUTS = 768;
constexpr int NNUE_HIDDEN = 64;
constexpr int NNUE_QA = 255;
constexpr int NNUE_SCALE = 400;

struct NNUENetwork {
    char magic[4] = { 'T', 'X', 'N', 'N' };
    uint32_t version = 1;
    uint32_t input_size = NNUE_INPUTS;
    uint32_t hidden_size = NNUE_HIDDEN;

    int16_t ft_weights[NNUE_INPUTS * NNUE_HIDDEN];
    int16_t ft_bias[NNUE_HIDDEN];
    int16_t out_weights[NNUE_HIDDEN * 2]; // [us hidden (64), them hidden (64)]
    int32_t out_bias = 0;

    uint64_t checksum = 0;
};

namespace nnue {
    // Initialize with deterministic classical-distilled weights (piece values + PSQT baked in)
    void init_default();

    bool is_loaded();
    std::string loaded_path();

    // Evaluate board position in centipawns from side-to-move perspective
    Score evaluate(const Board& board);

    // Save/load .nnue binary file with checksum verification
    bool save(const std::string& path, std::string& err);
    bool load(const std::string& path, std::string& err);

    const NNUENetwork& network();
}

} // namespace tactix

#endif // TACTIX_NNUE_H
