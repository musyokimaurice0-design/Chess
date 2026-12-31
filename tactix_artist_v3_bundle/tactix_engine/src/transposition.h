#ifndef TACTIX_TRANSPOSITION_H
#define TACTIX_TRANSPOSITION_H

#include "types.h"
#include <vector>

namespace tactix {

enum TTFlag : uint8_t {
    TT_NONE  = 0,
    TT_EXACT = 1,
    TT_LOWER = 2, // beta cutoff (score >= beta)
    TT_UPPER = 3  // fail low (score <= alpha)
};

struct TTEntry {
    Key key = 0;
    int16_t score = 0;
    uint16_t move_data = 0;
    int8_t depth = -1;
    uint8_t flag_age = 0; // low 2 bits = flag, high 6 bits = generation

    TTFlag flag() const { return TTFlag(flag_age & 3); }
    uint8_t age() const { return flag_age >> 2; }
    Move move() const { return Move(move_data); }
    void set(Key k, Score s, Move m, int d, TTFlag f, uint8_t g) {
        key = k;
        score = static_cast<int16_t>(s);
        move_data = m.data;
        depth = static_cast<int8_t>(d);
        flag_age = static_cast<uint8_t>((g << 2) | (f & 3));
    }
};

class TranspositionTable {
public:
    explicit TranspositionTable(size_t mb = 64);

    void resize(size_t mb);
    void clear();
    void new_search() { generation = (generation + 1) & 63; }

    bool probe(Key key, TTEntry& out) const;
    void store(Key key, Score score, Move move, int depth, TTFlag flag, int ply);
    int hashfull() const;

    static Score score_to_tt(Score score, int ply);
    static Score score_from_tt(Score score, int ply);

private:
    std::vector<TTEntry> table;
    size_t mask = 0;
    uint8_t generation = 0;
};

} // namespace tactix

#endif // TACTIX_TRANSPOSITION_H
