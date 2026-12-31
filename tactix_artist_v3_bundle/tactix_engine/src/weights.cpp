#include "weights.h"
#include <fstream>
#include <cstring>

namespace tactix {

namespace {
    TactixWeights g_weights;

    uint64_t fnv1a(const uint8_t* data, size_t len) {
        uint64_t h = 14695981039346656037ULL;
        for (size_t i = 0; i < len; ++i) {
            h ^= data[i];
            h *= 1099511628211ULL;
        }
        return h;
    }
}

TactixWeights& weights::current() {
    return g_weights;
}

uint64_t weights::compute_checksum(const TactixWeights& w) {
    size_t payload_len = sizeof(TactixWeights) - sizeof(uint64_t);
    return fnv1a(reinterpret_cast<const uint8_t*>(&w), payload_len);
}

bool weights::save_to_file(const std::string& path, const TactixWeights& w, std::string& err) {
    TactixWeights copy = w;
    copy.magic[0] = 'T'; copy.magic[1] = 'X'; copy.magic[2] = 'W'; copy.magic[3] = '1';
    copy.version = 1;
    copy.checksum = compute_checksum(copy);

    std::ofstream out(path, std::ios::binary);
    if (!out) {
        err = "Could not open file for writing: " + path;
        return false;
    }
    out.write(reinterpret_cast<const char*>(&copy), sizeof(TactixWeights));
    if (!out.good()) {
        err = "Failed writing weights to: " + path;
        return false;
    }
    return true;
}

bool weights::load_from_file(const std::string& path, TactixWeights& out, std::string& err) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        err = "Could not open weights file: " + path;
        return false;
    }
    TactixWeights tmp{};
    in.read(reinterpret_cast<char*>(&tmp), sizeof(TactixWeights));
    if (in.gcount() != static_cast<std::streamsize>(sizeof(TactixWeights))) {
        err = "Invalid weights file size: " + path;
        return false;
    }
    if (std::memcmp(tmp.magic, "TXW1", 4) != 0) {
        err = "Invalid weights magic header (expected TXW1)";
        return false;
    }
    if (tmp.version != 1) {
        err = "Unsupported weights file version";
        return false;
    }
    if (tmp.checksum != compute_checksum(tmp)) {
        err = "Weights file checksum mismatch (corrupted file)";
        return false;
    }
    out = tmp;
    g_weights = tmp;
    return true;
}

} // namespace tactix
