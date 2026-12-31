#include "transposition.h"
#include <cstring>

namespace tactix {

TranspositionTable::TranspositionTable(size_t mb) {
    resize(mb);
}

void TranspositionTable::resize(size_t mb) {
    if (mb < 1) mb = 1;
    if (mb > 2048) mb = 2048;
    size_t bytes = mb * 1024ULL * 1024ULL;
    size_t entry_count = bytes / sizeof(TTEntry);

    // Round down to power of 2 for fast bitmask indexing
    size_t pow2 = 1;
    while ((pow2 << 1) <= entry_count) pow2 <<= 1;

    table.assign(pow2, TTEntry{});
    mask = pow2 - 1;
    generation = 0;
}

void TranspositionTable::clear() {
    std::fill(table.begin(), table.end(), TTEntry{});
    generation = 0;
}

Score TranspositionTable::score_to_tt(Score score, int ply) {
    if (score >= SCORE_MATE_IN_MAX_PLY) return score + ply;
    if (score <= SCORE_MATED_IN_MAX_PLY) return score - ply;
    return score;
}

Score TranspositionTable::score_from_tt(Score score, int ply) {
    if (score >= SCORE_MATE_IN_MAX_PLY) return score - ply;
    if (score <= SCORE_MATED_IN_MAX_PLY) return score + ply;
    return score;
}

bool TranspositionTable::probe(Key key, TTEntry& out) const {
    if (table.empty()) return false;
    const TTEntry& e = table[key & mask];
    if (e.key == key && e.flag() != TT_NONE) {
        out = e;
        return true;
    }
    return false;
}

void TranspositionTable::store(Key key, Score score, Move move, int depth, TTFlag flag, int ply) {
    if (table.empty()) return;
    TTEntry& e = table[key & mask];

    // Replace policy: always replace empty, stale generation, same key with deeper/exact, or strictly deeper
    bool replace = (e.flag() == TT_NONE) ||
                   (e.age() != generation) ||
                   (e.key == key && (depth >= e.depth - 2 || flag == TT_EXACT)) ||
                   (depth >= e.depth);

    if (replace) {
        Move keep_move = move.is_ok() ? move : (e.key == key ? e.move() : MOVE_NONE);
        e.set(key, score_to_tt(score, ply), keep_move, depth, flag, generation);
    }
}

int TranspositionTable::hashfull() const {
    if (table.empty()) return 0;
    size_t sample = std::min<size_t>(1000, table.size());
    size_t used = 0;
    for (size_t i = 0; i < sample; ++i) {
        if (table[i].flag() != TT_NONE && table[i].age() == generation) {
            used++;
        }
    }
    return static_cast<int>((used * 1000) / sample);
}

} // namespace tactix
