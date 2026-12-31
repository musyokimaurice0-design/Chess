#ifndef TACTIX_BOARD_H
#define TACTIX_BOARD_H

#include "types.h"
#include "bitboard.h"
#include <string>
#include <vector>

namespace tactix {

constexpr const char* START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

struct UndoInfo {
    Piece captured = NO_PIECE;
    int castling_rights = NO_CASTLING;
    Square ep_square = SQ_NONE;
    int halfmove_clock = 0;
    Key hash_key = 0;
    Key pawn_hash_key = 0;
};

class Board {
public:
    Board();
    explicit Board(const std::string& fen);

    void set_fen(const std::string& fen);
    std::string to_fen() const;
    std::string pretty() const;

    // Accessors
    Piece piece_on(Square s) const { return squares[s]; }
    bool empty(Square s) const { return squares[s] == NO_PIECE; }
    Color side() const { return side_to_move; }
    int castling() const { return castling_rights; }
    Square ep_sq() const { return ep_square; }
    int halfmove() const { return halfmove_clock; }
    int fullmove() const { return fullmove_number; }
    Key key() const { return hash_key; }
    Key pawn_key() const { return pawn_hash_key; }
    Square king_square(Color c) const { return king_sq[c]; }

    Bitboard pieces(Color c) const { return by_color[c]; }
    Bitboard pieces(PieceType pt) const { return by_type[pt]; }
    Bitboard pieces(Color c, PieceType pt) const { return by_color[c] & by_type[pt]; }
    Bitboard occupied() const { return all_pieces; }

    int count(Color c, PieceType pt) const { return piece_count[c][pt]; }
    int non_pawn_mat(Color c) const { return non_pawn_material[c]; }
    bool has_non_pawn(Color c) const { return non_pawn_material[c] > 0; }
    int total_material(Color c) const;
    int material_balance(Color c) const;
    int game_phase() const; // 0 (endgame) .. 24 (opening/middlegame)

    // Move execution
    bool make_move(Move m, UndoInfo& undo);
    void unmake_move(Move m, const UndoInfo& undo);
    void make_null_move(UndoInfo& undo);
    void unmake_null_move(const UndoInfo& undo);

    // Attack & check queries
    bool is_square_attacked(Square sq, Color by) const;
    Bitboard attackers_to(Square sq, Bitboard occ) const;
    Bitboard attackers_to(Square sq) const { return attackers_to(sq, all_pieces); }
    bool in_check(Color c) const { return is_square_attacked(king_sq[c], ~c); }
    bool in_check() const { return in_check(side_to_move); }
    bool gives_check(Move m) const;

    // Move helpers
    bool is_capture(Move m) const {
        return squares[m.to()] != NO_PIECE || m.type() == EN_PASSANT;
    }
    Piece captured_piece(Move m) const {
        return m.type() == EN_PASSANT ? make_piece(~side_to_move, PAWN) : squares[m.to()];
    }
    bool is_legal_move(Move m);
    bool is_pseudo_legal(Move m) const;
    Move uci_to_move(const std::string& uci) const;
    std::string move_to_san(Move m);

    // Static Exchange Evaluation (centipawns)
    int see(Move m) const;
    bool see_ge(Move m, int threshold) const { return see(m) >= threshold; }

    // Draw / repetition
    bool is_repetition(int count_needed = 2) const;
    bool is_fifty_move_draw() const { return halfmove_clock >= 100; }
    bool is_insufficient_material() const;
    bool is_draw(int ply = 0) const;

    // History access
    int history_size() const { return static_cast<int>(key_history.size()); }
    void clear_history();

    // Verify internal bitboard consistency (debug/tests)
    bool verify_consistency() const;

    // Recompute hash from scratch
    Key compute_key() const;
    Key compute_pawn_key() const;

private:
    Piece squares[SQUARE_NB];
    Bitboard by_type[PIECE_TYPE_NB];
    Bitboard by_color[COLOR_NB];
    Bitboard all_pieces;
    Square king_sq[COLOR_NB];
    int piece_count[COLOR_NB][PIECE_TYPE_NB];
    int non_pawn_material[COLOR_NB];

    Color side_to_move;
    int castling_rights;
    Square ep_square;
    int halfmove_clock;
    int fullmove_number;

    Key hash_key;
    Key pawn_hash_key;

    std::vector<Key> key_history;

    void clear();
    void put_piece(Piece p, Square s);
    void remove_piece(Square s);
    void move_piece(Square from, Square to);
};

} // namespace tactix

#endif // TACTIX_BOARD_H
