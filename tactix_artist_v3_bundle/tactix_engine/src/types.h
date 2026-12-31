#ifndef TACTIX_TYPES_H
#define TACTIX_TYPES_H

#include <cstdint>
#include <string>
#include <cmath>
#include <algorithm>

namespace tactix {

using Bitboard = uint64_t;
using Key = uint64_t;
using Score = int32_t;

constexpr int MAX_PLY = 128;
constexpr int MAX_MOVES = 256;
constexpr int MAX_GAME_PLY = 1024;

constexpr Score SCORE_ZERO = 0;
constexpr Score SCORE_INFINITE = 32000;
constexpr Score SCORE_MATE = 31000;
constexpr Score SCORE_MATE_IN_MAX_PLY = SCORE_MATE - MAX_PLY;
constexpr Score SCORE_MATED_IN_MAX_PLY = -SCORE_MATE + MAX_PLY;
constexpr Score SCORE_NONE = 32001;

enum Color : int {
    WHITE = 0,
    BLACK = 1,
    COLOR_NB = 2
};

constexpr Color operator~(Color c) { return Color(c ^ 1); }

enum PieceType : int {
    NO_PIECE_TYPE = 0,
    PAWN = 1,
    KNIGHT = 2,
    BISHOP = 3,
    ROOK = 4,
    QUEEN = 5,
    KING = 6,
    PIECE_TYPE_NB = 7
};

enum Piece : int {
    NO_PIECE = 0,
    W_PAWN = 1, W_KNIGHT, W_BISHOP, W_ROOK, W_QUEEN, W_KING,
    B_PAWN = 9, B_KNIGHT, B_BISHOP, B_ROOK, B_QUEEN, B_KING,
    PIECE_NB = 16
};

constexpr Piece make_piece(Color c, PieceType pt) {
    return Piece((c << 3) | pt);
}

constexpr PieceType type_of(Piece p) {
    return PieceType(p & 7);
}

constexpr Color color_of(Piece p) {
    return Color((p >> 3) & 1);
}

enum Square : int {
    SQ_A1 = 0, SQ_B1, SQ_C1, SQ_D1, SQ_E1, SQ_F1, SQ_G1, SQ_H1,
    SQ_A2, SQ_B2, SQ_C2, SQ_D2, SQ_E2, SQ_F2, SQ_G2, SQ_H2,
    SQ_A3, SQ_B3, SQ_C3, SQ_D3, SQ_E3, SQ_F3, SQ_G3, SQ_H3,
    SQ_A4, SQ_B4, SQ_C4, SQ_D4, SQ_E4, SQ_F4, SQ_G4, SQ_H4,
    SQ_A5, SQ_B5, SQ_C5, SQ_D5, SQ_E5, SQ_F5, SQ_G5, SQ_H5,
    SQ_A6, SQ_B6, SQ_C6, SQ_D6, SQ_E6, SQ_F6, SQ_G6, SQ_H6,
    SQ_A7, SQ_B7, SQ_C7, SQ_D7, SQ_E7, SQ_F7, SQ_G7, SQ_H7,
    SQ_A8, SQ_B8, SQ_C8, SQ_D8, SQ_E8, SQ_F8, SQ_G8, SQ_H8,
    SQ_NONE = 64,
    SQUARE_NB = 64
};

constexpr Square make_square(int file, int rank) {
    return Square((rank << 3) | file);
}

constexpr int file_of(Square s) { return s & 7; }
constexpr int rank_of(Square s) { return s >> 3; }
constexpr Square flip_rank(Square s) { return Square(s ^ 56); }
constexpr Square relative_square(Color c, Square s) { return c == WHITE ? s : flip_rank(s); }
constexpr int relative_rank(Color c, int r) { return c == WHITE ? r : (7 - r); }
constexpr int relative_rank(Color c, Square s) { return relative_rank(c, rank_of(s)); }
constexpr bool is_ok(Square s) { return s >= SQ_A1 && s <= SQ_H8; }

enum CastlingRights : int {
    NO_CASTLING = 0,
    WHITE_OO  = 1,
    WHITE_OOO = 2,
    BLACK_OO  = 4,
    BLACK_OOO = 8,
    ALL_CASTLING = 15
};

// Move encoding (16-bit compact representation)
// bits  0-5 : from square
// bits  6-11: to square
// bits 12-13: promotion piece type - 2 (0=N, 1=B, 2=R, 3=Q)
// bits 14-15: special move flag (0=normal, 1=promotion, 2=en passant, 3=castling)
enum MoveType : int {
    NORMAL     = 0,
    PROMOTION  = 1 << 14,
    EN_PASSANT = 2 << 14,
    CASTLING   = 3 << 14
};

struct Move {
    uint16_t data = 0;

    constexpr Move() = default;
    constexpr explicit Move(uint16_t d) : data(d) {}

    constexpr Square from() const { return Square(data & 0x3F); }
    constexpr Square to() const { return Square((data >> 6) & 0x3F); }
    constexpr MoveType type() const { return MoveType(data & (3 << 14)); }
    constexpr PieceType promotion_type() const { return PieceType(((data >> 12) & 3) + KNIGHT); }

    constexpr bool is_ok() const { return data != 0; }
    constexpr bool operator==(const Move& o) const { return data == o.data; }
    constexpr bool operator!=(const Move& o) const { return data != o.data; }

    static constexpr Move make(Square from, Square to, MoveType mt = NORMAL, PieceType pt = KNIGHT) {
        return Move(static_cast<uint16_t>(
            from | (to << 6) | mt | (mt == PROMOTION ? ((pt - KNIGHT) << 12) : 0)
        ));
    }

    static constexpr Move none() { return Move(0); }

    std::string to_uci() const {
        if (!is_ok()) return "0000";
        std::string s;
        s += char('a' + file_of(from()));
        s += char('1' + rank_of(from()));
        s += char('a' + file_of(to()));
        s += char('1' + rank_of(to()));
        if (type() == PROMOTION) {
            constexpr char pc[] = "nbrq";
            s += pc[promotion_type() - KNIGHT];
        }
        return s;
    }
};

constexpr Move MOVE_NONE = Move::none();

inline Square string_to_square(const std::string& s) {
    if (s.size() < 2) return SQ_NONE;
    int f = s[0] - 'a';
    int r = s[1] - '1';
    if (f < 0 || f > 7 || r < 0 || r > 7) return SQ_NONE;
    return make_square(f, r);
}

inline std::string square_to_string(Square s) {
    if (!is_ok(s)) return "-";
    std::string res;
    res += char('a' + file_of(s));
    res += char('1' + rank_of(s));
    return res;
}

inline char piece_to_char(Piece p) {
    switch (p) {
        case W_PAWN:   return 'P';
        case W_KNIGHT: return 'N';
        case W_BISHOP: return 'B';
        case W_ROOK:   return 'R';
        case W_QUEEN:  return 'Q';
        case W_KING:   return 'K';
        case B_PAWN:   return 'p';
        case B_KNIGHT: return 'n';
        case B_BISHOP: return 'b';
        case B_ROOK:   return 'r';
        case B_QUEEN:  return 'q';
        case B_KING:   return 'k';
        default:       return '.';
    }
}

inline Piece char_to_piece(char c) {
    switch (c) {
        case 'P': return W_PAWN;
        case 'N': return W_KNIGHT;
        case 'B': return W_BISHOP;
        case 'R': return W_ROOK;
        case 'Q': return W_QUEEN;
        case 'K': return W_KING;
        case 'p': return B_PAWN;
        case 'n': return B_KNIGHT;
        case 'b': return B_BISHOP;
        case 'r': return B_ROOK;
        case 'q': return B_QUEEN;
        case 'k': return B_KING;
        default:  return NO_PIECE;
    }
}

inline std::string piece_type_name(PieceType pt) {
    switch (pt) {
        case PAWN:   return "pawn";
        case KNIGHT: return "knight";
        case BISHOP: return "bishop";
        case ROOK:   return "rook";
        case QUEEN:  return "queen";
        case KING:   return "king";
        default:     return "none";
    }
}

// Classical material values in centipawns
constexpr Score PIECE_VALUE_MG[PIECE_TYPE_NB] = { 0, 100, 325, 340, 500, 975, 20000 };
constexpr Score PIECE_VALUE_EG[PIECE_TYPE_NB] = { 0, 100, 315, 330, 510, 960, 20000 };
constexpr Score PIECE_VALUE_SIMPLE[PIECE_TYPE_NB] = { 0, 100, 320, 330, 500, 900, 20000 };

// Tapered score packing (MG in low 16 bits, EG in high 16 bits, standard 32-bit packed format)
using PackedScore = int32_t;

constexpr PackedScore make_score(int mg, int eg) {
    return static_cast<PackedScore>((static_cast<uint32_t>(eg) << 16) + mg);
}

constexpr Score mg_value(PackedScore s) {
    return static_cast<Score>(static_cast<int16_t>(static_cast<uint16_t>(s)));
}

constexpr Score eg_value(PackedScore s) {
    return static_cast<Score>(static_cast<int16_t>(static_cast<uint16_t>((static_cast<uint32_t>(s) + 0x8000) >> 16)));
}

inline bool is_mate_score(Score s) {
    return std::abs(s) >= SCORE_MATE_IN_MAX_PLY && std::abs(s) <= SCORE_MATE;
}

inline int mate_in_plies(Score s) {
    return s > 0 ? (SCORE_MATE - s) : (-SCORE_MATE - s);
}

inline int mate_in_moves(Score s) {
    int plies = mate_in_plies(s);
    return s > 0 ? (plies + 1) / 2 : (plies - 1) / 2;
}

struct MoveList {
    Move moves[MAX_MOVES];
    int count = 0;

    void push_back(Move m) { moves[count++] = m; }
    int size() const { return count; }
    bool empty() const { return count == 0; }
    Move& operator[](int i) { return moves[i]; }
    const Move& operator[](int i) const { return moves[i]; }
    Move* begin() { return moves; }
    Move* end() { return moves + count; }
    const Move* begin() const { return moves; }
    const Move* end() const { return moves + count; }
    void clear() { count = 0; }
};

} // namespace tactix

#endif // TACTIX_TYPES_H
