#include "board.h"
#include "zobrist.h"
#include "movegen.h"
#include <sstream>
#include <cstring>
#include <cctype>

namespace tactix {

namespace {
    // Castling rights mask indexed by square
    constexpr int CASTLING_MASK[SQUARE_NB] = {
        13, 15, 15, 15, 12, 15, 15, 14,
        15, 15, 15, 15, 15, 15, 15, 15,
        15, 15, 15, 15, 15, 15, 15, 15,
        15, 15, 15, 15, 15, 15, 15, 15,
        15, 15, 15, 15, 15, 15, 15, 15,
        15, 15, 15, 15, 15, 15, 15, 15,
        15, 15, 15, 15, 15, 15, 15, 15,
         7, 15, 15, 15,  3, 15, 15, 11
    };

    constexpr int SEE_VALUE[PIECE_TYPE_NB] = { 0, 100, 320, 330, 500, 950, 20000 };
}

Board::Board() {
    bitboards::init();
    zobrist::init();
    set_fen(START_FEN);
}

Board::Board(const std::string& fen) {
    bitboards::init();
    zobrist::init();
    set_fen(fen);
}

void Board::clear() {
    std::memset(squares, 0, sizeof(squares));
    std::memset(by_type, 0, sizeof(by_type));
    std::memset(by_color, 0, sizeof(by_color));
    std::memset(piece_count, 0, sizeof(piece_count));
    std::memset(non_pawn_material, 0, sizeof(non_pawn_material));
    all_pieces = 0;
    king_sq[WHITE] = SQ_NONE;
    king_sq[BLACK] = SQ_NONE;
    side_to_move = WHITE;
    castling_rights = NO_CASTLING;
    ep_square = SQ_NONE;
    halfmove_clock = 0;
    fullmove_number = 1;
    hash_key = 0;
    pawn_hash_key = 0;
    key_history.clear();
}

void Board::put_piece(Piece p, Square s) {
    Color c = color_of(p);
    PieceType pt = type_of(p);
    Bitboard b = square_bb(s);

    squares[s] = p;
    by_color[c] |= b;
    by_type[pt] |= b;
    all_pieces |= b;
    piece_count[c][pt]++;
    if (pt == KING) {
        king_sq[c] = s;
    } else if (pt != PAWN) {
        non_pawn_material[c] += PIECE_VALUE_MG[pt];
    }
    hash_key ^= zobrist::psq[p][s];
    if (pt == PAWN) pawn_hash_key ^= zobrist::pawn_key[p][s];
}

void Board::remove_piece(Square s) {
    Piece p = squares[s];
    if (p == NO_PIECE) return;
    Color c = color_of(p);
    PieceType pt = type_of(p);
    Bitboard b = square_bb(s);

    squares[s] = NO_PIECE;
    by_color[c] ^= b;
    by_type[pt] ^= b;
    all_pieces ^= b;
    piece_count[c][pt]--;
    if (pt != PAWN && pt != KING) {
        non_pawn_material[c] -= PIECE_VALUE_MG[pt];
    }
    hash_key ^= zobrist::psq[p][s];
    if (pt == PAWN) pawn_hash_key ^= zobrist::pawn_key[p][s];
}

void Board::move_piece(Square from, Square to) {
    Piece p = squares[from];
    Color c = color_of(p);
    PieceType pt = type_of(p);
    Bitboard from_to = square_bb(from) | square_bb(to);

    squares[from] = NO_PIECE;
    squares[to] = p;
    by_color[c] ^= from_to;
    by_type[pt] ^= from_to;
    all_pieces ^= from_to;
    if (pt == KING) king_sq[c] = to;

    hash_key ^= zobrist::psq[p][from] ^ zobrist::psq[p][to];
    if (pt == PAWN) pawn_hash_key ^= zobrist::pawn_key[p][from] ^ zobrist::pawn_key[p][to];
}

void Board::set_fen(const std::string& fen) {
    clear();
    std::istringstream ss(fen);
    std::string board_str, stm_str, castle_str, ep_str;
    ss >> board_str >> stm_str >> castle_str >> ep_str >> halfmove_clock >> fullmove_number;

    int r = 7, f = 0;
    for (char c : board_str) {
        if (c == '/') {
            r--;
            f = 0;
        } else if (c >= '1' && c <= '8') {
            f += c - '0';
        } else {
            Piece p = char_to_piece(c);
            if (p != NO_PIECE && r >= 0 && r < 8 && f >= 0 && f < 8) {
                put_piece(p, make_square(f, r));
            }
            f++;
        }
    }

    side_to_move = (stm_str == "b") ? BLACK : WHITE;
    if (side_to_move == BLACK) hash_key ^= zobrist::side;

    castling_rights = NO_CASTLING;
    for (char c : castle_str) {
        if (c == 'K') castling_rights |= WHITE_OO;
        else if (c == 'Q') castling_rights |= WHITE_OOO;
        else if (c == 'k') castling_rights |= BLACK_OO;
        else if (c == 'q') castling_rights |= BLACK_OOO;
    }
    hash_key ^= zobrist::castling[castling_rights];

    ep_square = (ep_str != "-" && ep_str.size() == 2) ? string_to_square(ep_str) : SQ_NONE;
    if (ep_square != SQ_NONE) hash_key ^= zobrist::enpassant[file_of(ep_square)];

    if (fullmove_number < 1) fullmove_number = 1;
    key_history.push_back(hash_key);
}

std::string Board::to_fen() const {
    std::string fen;
    for (int r = 7; r >= 0; --r) {
        int empty_cnt = 0;
        for (int f = 0; f < 8; ++f) {
            Piece p = squares[make_square(f, r)];
            if (p == NO_PIECE) {
                empty_cnt++;
            } else {
                if (empty_cnt > 0) {
                    fen += char('0' + empty_cnt);
                    empty_cnt = 0;
                }
                fen += piece_to_char(p);
            }
        }
        if (empty_cnt > 0) fen += char('0' + empty_cnt);
        if (r > 0) fen += '/';
    }

    fen += side_to_move == WHITE ? " w " : " b ";

    std::string cr;
    if (castling_rights & WHITE_OO)  cr += 'K';
    if (castling_rights & WHITE_OOO) cr += 'Q';
    if (castling_rights & BLACK_OO)  cr += 'k';
    if (castling_rights & BLACK_OOO) cr += 'q';
    fen += cr.empty() ? "-" : cr;

    fen += ' ';
    fen += ep_square != SQ_NONE ? square_to_string(ep_square) : "-";
    fen += ' ' + std::to_string(halfmove_clock);
    fen += ' ' + std::to_string(fullmove_number);
    return fen;
}

std::string Board::pretty() const {
    std::string s = "\n +---+---+---+---+---+---+---+---+\n";
    for (int r = 7; r >= 0; --r) {
        s += " |";
        for (int f = 0; f < 8; ++f) {
            s += ' ';
            s += piece_to_char(squares[make_square(f, r)]);
            s += " |";
        }
        s += ' ';
        s += char('1' + r);
        s += "\n +---+---+---+---+---+---+---+---+\n";
    }
    s += "   a   b   c   d   e   f   g   h\n";
    s += " FEN: " + to_fen() + "\n";
    return s;
}

int Board::total_material(Color c) const {
    return piece_count[c][PAWN]   * PIECE_VALUE_SIMPLE[PAWN]   +
           piece_count[c][KNIGHT] * PIECE_VALUE_SIMPLE[KNIGHT] +
           piece_count[c][BISHOP] * PIECE_VALUE_SIMPLE[BISHOP] +
           piece_count[c][ROOK]   * PIECE_VALUE_SIMPLE[ROOK]   +
           piece_count[c][QUEEN]  * PIECE_VALUE_SIMPLE[QUEEN];
}

int Board::material_balance(Color c) const {
    return total_material(c) - total_material(~c);
}

int Board::game_phase() const {
    int phase = (piece_count[WHITE][KNIGHT] + piece_count[BLACK][KNIGHT]) * 1 +
                (piece_count[WHITE][BISHOP] + piece_count[BLACK][BISHOP]) * 1 +
                (piece_count[WHITE][ROOK]   + piece_count[BLACK][ROOK])   * 2 +
                (piece_count[WHITE][QUEEN]  + piece_count[BLACK][QUEEN])  * 4;
    return std::min(phase, 24);
}

bool Board::is_square_attacked(Square sq, Color by) const {
    if (pawn_attacks(~by, sq) & pieces(by, PAWN)) return true;
    if (knight_attacks(sq) & pieces(by, KNIGHT)) return true;
    if (king_attacks(sq) & pieces(by, KING)) return true;
    if (bishop_attacks(sq, all_pieces) & (pieces(by, BISHOP) | pieces(by, QUEEN))) return true;
    if (rook_attacks(sq, all_pieces) & (pieces(by, ROOK) | pieces(by, QUEEN))) return true;
    return false;
}

Bitboard Board::attackers_to(Square sq, Bitboard occ) const {
    return (pawn_attacks(BLACK, sq) & pieces(WHITE, PAWN)) |
           (pawn_attacks(WHITE, sq) & pieces(BLACK, PAWN)) |
           (knight_attacks(sq) & by_type[KNIGHT]) |
           (king_attacks(sq) & by_type[KING]) |
           (bishop_attacks(sq, occ) & (by_type[BISHOP] | by_type[QUEEN])) |
           (rook_attacks(sq, occ) & (by_type[ROOK] | by_type[QUEEN]));
}

bool Board::make_move(Move m, UndoInfo& undo) {
    undo.castling_rights = castling_rights;
    undo.ep_square = ep_square;
    undo.halfmove_clock = halfmove_clock;
    undo.hash_key = hash_key;
    undo.pawn_hash_key = pawn_hash_key;
    undo.captured = NO_PIECE;

    Color us = side_to_move;
    Color them = ~us;
    Square from = m.from();
    Square to = m.to();
    MoveType mt = m.type();
    Piece moving = squares[from];
    PieceType pt = type_of(moving);

    // Clear old ep hash
    if (ep_square != SQ_NONE) {
        hash_key ^= zobrist::enpassant[file_of(ep_square)];
        ep_square = SQ_NONE;
    }

    halfmove_clock++;

    if (mt == EN_PASSANT) {
        Square cap_sq = (us == WHITE) ? Square(to - 8) : Square(to + 8);
        undo.captured = squares[cap_sq];
        remove_piece(cap_sq);
        move_piece(from, to);
        halfmove_clock = 0;
    } else if (mt == CASTLING) {
        move_piece(from, to);
        if (to == SQ_G1) move_piece(SQ_H1, SQ_F1);
        else if (to == SQ_C1) move_piece(SQ_A1, SQ_D1);
        else if (to == SQ_G8) move_piece(SQ_H8, SQ_F8);
        else if (to == SQ_C8) move_piece(SQ_A8, SQ_D8);
    } else {
        if (squares[to] != NO_PIECE) {
            undo.captured = squares[to];
            remove_piece(to);
            halfmove_clock = 0;
        }
        if (mt == PROMOTION) {
            remove_piece(from);
            put_piece(make_piece(us, m.promotion_type()), to);
            halfmove_clock = 0;
        } else {
            move_piece(from, to);
        }
    }

    if (pt == PAWN) {
        halfmove_clock = 0;
        if (std::abs(int(to) - int(from)) == 16) {
            ep_square = (us == WHITE) ? Square(from + 8) : Square(from - 8);
            hash_key ^= zobrist::enpassant[file_of(ep_square)];
        }
    }

    // Update castling rights
    int new_cr = castling_rights & CASTLING_MASK[from] & CASTLING_MASK[to];
    if (new_cr != castling_rights) {
        hash_key ^= zobrist::castling[castling_rights];
        castling_rights = new_cr;
        hash_key ^= zobrist::castling[castling_rights];
    }

    // Switch side
    side_to_move = them;
    hash_key ^= zobrist::side;
    if (us == BLACK) fullmove_number++;

    // Legality check: did our move leave our king in check?
    if (is_square_attacked(king_sq[us], them)) {
        unmake_move(m, undo);
        return false;
    }

    key_history.push_back(hash_key);
    return true;
}

void Board::unmake_move(Move m, const UndoInfo& undo) {
    if (!key_history.empty() && key_history.back() == hash_key) {
        key_history.pop_back();
    }

    Color them = side_to_move;
    Color us = ~them;
    side_to_move = us;
    if (us == BLACK) fullmove_number--;

    Square from = m.from();
    Square to = m.to();
    MoveType mt = m.type();

    if (mt == EN_PASSANT) {
        move_piece(to, from);
        Square cap_sq = (us == WHITE) ? Square(to - 8) : Square(to + 8);
        put_piece(undo.captured, cap_sq);
    } else if (mt == CASTLING) {
        move_piece(to, from);
        if (to == SQ_G1) move_piece(SQ_F1, SQ_H1);
        else if (to == SQ_C1) move_piece(SQ_D1, SQ_A1);
        else if (to == SQ_G8) move_piece(SQ_F8, SQ_H8);
        else if (to == SQ_C8) move_piece(SQ_D8, SQ_A8);
    } else if (mt == PROMOTION) {
        remove_piece(to);
        put_piece(make_piece(us, PAWN), from);
        if (undo.captured != NO_PIECE) put_piece(undo.captured, to);
    } else {
        move_piece(to, from);
        if (undo.captured != NO_PIECE) put_piece(undo.captured, to);
    }

    castling_rights = undo.castling_rights;
    ep_square = undo.ep_square;
    halfmove_clock = undo.halfmove_clock;
    hash_key = undo.hash_key;
    pawn_hash_key = undo.pawn_hash_key;
}

void Board::make_null_move(UndoInfo& undo) {
    undo.castling_rights = castling_rights;
    undo.ep_square = ep_square;
    undo.halfmove_clock = halfmove_clock;
    undo.hash_key = hash_key;
    undo.pawn_hash_key = pawn_hash_key;
    undo.captured = NO_PIECE;

    if (ep_square != SQ_NONE) {
        hash_key ^= zobrist::enpassant[file_of(ep_square)];
        ep_square = SQ_NONE;
    }

    halfmove_clock++;
    side_to_move = ~side_to_move;
    hash_key ^= zobrist::side;
    if (side_to_move == WHITE) fullmove_number++;
    key_history.push_back(hash_key);
}

void Board::unmake_null_move(const UndoInfo& undo) {
    if (!key_history.empty()) key_history.pop_back();
    if (side_to_move == WHITE) fullmove_number--;
    side_to_move = ~side_to_move;
    castling_rights = undo.castling_rights;
    ep_square = undo.ep_square;
    halfmove_clock = undo.halfmove_clock;
    hash_key = undo.hash_key;
    pawn_hash_key = undo.pawn_hash_key;
}

bool Board::gives_check(Move m) const {
    Board copy = *this;
    UndoInfo u;
    if (!copy.make_move(m, u)) return false;
    return copy.in_check(copy.side_to_move);
}

bool Board::is_legal_move(Move m) {
    MoveList legal;
    movegen::generate_legal(*this, legal);
    for (int i = 0; i < legal.size(); ++i) {
        if (legal[i] == m) return true;
    }
    return false;
}

bool Board::is_pseudo_legal(Move m) const {
    if (!m.is_ok()) return false;
    Square from = m.from();
    Square to = m.to();
    Piece p = squares[from];
    if (p == NO_PIECE || color_of(p) != side_to_move) return false;
    Piece target = squares[to];
    if (target != NO_PIECE && color_of(target) == side_to_move) return false;
    return true;
}

Move Board::uci_to_move(const std::string& uci) const {
    if (uci.size() < 4) return MOVE_NONE;
    Square from = string_to_square(uci.substr(0, 2));
    Square to = string_to_square(uci.substr(2, 2));
    if (!is_ok(from) || !is_ok(to)) return MOVE_NONE;

    PieceType promo = NO_PIECE_TYPE;
    if (uci.size() >= 5) {
        switch (std::tolower(uci[4])) {
            case 'n': promo = KNIGHT; break;
            case 'b': promo = BISHOP; break;
            case 'r': promo = ROOK; break;
            case 'q': promo = QUEEN; break;
            default: break;
        }
    }

    Board copy = *this;
    MoveList legal;
    movegen::generate_legal(copy, legal);
    for (int i = 0; i < legal.size(); ++i) {
        Move m = legal[i];
        if (m.from() == from && m.to() == to) {
            if (m.type() == PROMOTION) {
                if (m.promotion_type() == promo) return m;
            } else {
                return m;
            }
        }
    }
    return MOVE_NONE;
}

std::string Board::move_to_san(Move m) {
    if (!m.is_ok()) return "0000";
    if (m.type() == CASTLING) {
        std::string s = (file_of(m.to()) == 6) ? "O-O" : "O-O-O";
        UndoInfo u;
        if (make_move(m, u)) {
            if (in_check()) {
                MoveList next;
                movegen::generate_legal(*this, next);
                s += next.empty() ? "#" : "+";
            }
            unmake_move(m, u);
        }
        return s;
    }

    Piece p = squares[m.from()];
    PieceType pt = type_of(p);
    bool cap = is_capture(m);
    std::string s;

    if (pt == PAWN) {
        if (cap) s += char('a' + file_of(m.from()));
    } else {
        constexpr char pchar[] = " PNBRQK";
        s += pchar[pt];

        // Disambiguation
        MoveList legal;
        movegen::generate_legal(*this, legal);
        bool same_file = false, same_rank = false, ambiguous = false;
        for (int i = 0; i < legal.size(); ++i) {
            Move o = legal[i];
            if (o != m && o.to() == m.to() && squares[o.from()] == p) {
                ambiguous = true;
                if (file_of(o.from()) == file_of(m.from())) same_file = true;
                if (rank_of(o.from()) == rank_of(m.from())) same_rank = true;
            }
        }
        if (ambiguous) {
            if (!same_file) s += char('a' + file_of(m.from()));
            else if (!same_rank) s += char('1' + rank_of(m.from()));
            else {
                s += char('a' + file_of(m.from()));
                s += char('1' + rank_of(m.from()));
            }
        }
    }

    if (cap) s += 'x';
    s += square_to_string(m.to());
    if (m.type() == PROMOTION) {
        constexpr char pchar[] = " PNBRQK";
        s += '=';
        s += pchar[m.promotion_type()];
    }

    UndoInfo u;
    if (make_move(m, u)) {
        if (in_check()) {
            MoveList next;
            movegen::generate_legal(*this, next);
            s += next.empty() ? "#" : "+";
        }
        unmake_move(m, u);
    }
    return s;
}

int Board::see(Move m) const {
    if (!m.is_ok()) return 0;
    if (m.type() == CASTLING) return 0;

    Square from = m.from();
    Square to = m.to();
    Piece moving = squares[from];
    if (moving == NO_PIECE) return 0;

    int gain[32];
    int d = 0;

    Color stm = side_to_move;
    Bitboard occ = all_pieces;
    Bitboard from_set = square_bb(from);

    if (m.type() == EN_PASSANT) {
        gain[0] = SEE_VALUE[PAWN];
        Square cap_sq = (stm == WHITE) ? Square(to - 8) : Square(to + 8);
        occ ^= square_bb(cap_sq);
    } else {
        gain[0] = squares[to] != NO_PIECE ? SEE_VALUE[type_of(squares[to])] : 0;
    }

    PieceType att_pt = type_of(moving);
    if (m.type() == PROMOTION) {
        att_pt = m.promotion_type();
        gain[0] += SEE_VALUE[att_pt] - SEE_VALUE[PAWN];
    }

    Bitboard diag_sliders = by_type[BISHOP] | by_type[QUEEN];
    Bitboard orth_sliders = by_type[ROOK] | by_type[QUEEN];

    occ ^= from_set;
    Bitboard attackers = attackers_to(to, occ) & occ;

    stm = ~stm;

    while (true) {
        d++;
        if (d >= 31) break;

        gain[d] = SEE_VALUE[att_pt] - gain[d - 1];
        if (std::max(-gain[d - 1], gain[d]) < 0) break;

        // Find least valuable attacker for stm
        Bitboard stm_att = attackers & by_color[stm];
        if (!stm_att) break;

        PieceType next_pt = NO_PIECE_TYPE;
        Bitboard lva = 0;
        for (int pt = PAWN; pt <= KING; ++pt) {
            Bitboard bb = stm_att & by_type[pt];
            if (bb) {
                next_pt = PieceType(pt);
                lva = bb & -bb; // isolate LSB
                break;
            }
        }
        if (!lva) break;

        occ ^= lva;
        // X-ray attackers revealed by removing lva
        if (next_pt == PAWN || next_pt == BISHOP || next_pt == QUEEN) {
            attackers |= bishop_attacks(to, occ) & diag_sliders;
        }
        if (next_pt == ROOK || next_pt == QUEEN) {
            attackers |= rook_attacks(to, occ) & orth_sliders;
        }
        attackers &= occ;

        att_pt = next_pt;
        stm = ~stm;
    }

    while (--d > 0) {
        gain[d - 1] = -std::max(-gain[d - 1], gain[d]);
    }
    return gain[0];
}

bool Board::is_repetition(int count_needed) const {
    if (key_history.empty() || halfmove_clock < 4) return false;
    int hits = 1; // current position
    int n = static_cast<int>(key_history.size());
    int limit = std::max(0, n - 1 - halfmove_clock);
    for (int i = n - 3; i >= limit; i -= 2) {
        if (key_history[i] == hash_key) {
            if (++hits >= count_needed) return true;
        }
    }
    return false;
}

bool Board::is_insufficient_material() const {
    if (by_type[PAWN] | by_type[ROOK] | by_type[QUEEN]) return false;
    int wn = piece_count[WHITE][KNIGHT];
    int wb = piece_count[WHITE][BISHOP];
    int bn = piece_count[BLACK][KNIGHT];
    int bb = piece_count[BLACK][BISHOP];
    int wm = wn + wb;
    int bm = bn + bb;

    if (wm == 0 && bm == 0) return true;                  // K vs K
    if ((wm == 1 && bm == 0) || (wm == 0 && bm == 1)) return true; // K+minor vs K
    if (wm == 1 && bm == 1 && wb == 1 && bb == 1) {       // KB vs KB same color
        Bitboard wbb = pieces(WHITE, BISHOP);
        Bitboard bbb = pieces(BLACK, BISHOP);
        bool w_dark = (wbb & DARK_SQUARES_BB) != 0;
        bool b_dark = (bbb & DARK_SQUARES_BB) != 0;
        if (w_dark == b_dark) return true;
    }
    return false;
}

bool Board::is_draw(int ply) const {
    if (is_fifty_move_draw()) return true;
    if (is_insufficient_material()) return true;
    return is_repetition(ply == 0 ? 3 : 2);
}

void Board::clear_history() {
    key_history.clear();
    key_history.push_back(hash_key);
}

Key Board::compute_key() const {
    Key k = 0;
    for (int s = 0; s < 64; ++s) {
        if (squares[s] != NO_PIECE) k ^= zobrist::psq[squares[s]][s];
    }
    if (side_to_move == BLACK) k ^= zobrist::side;
    k ^= zobrist::castling[castling_rights];
    if (ep_square != SQ_NONE) k ^= zobrist::enpassant[file_of(ep_square)];
    return k;
}

Key Board::compute_pawn_key() const {
    Key k = 0;
    Bitboard pawns = by_type[PAWN];
    while (pawns) {
        Square s = pop_lsb(pawns);
        k ^= zobrist::pawn_key[squares[s]][s];
    }
    return k;
}

bool Board::verify_consistency() const {
    if (compute_key() != hash_key) return false;
    if (compute_pawn_key() != pawn_hash_key) return false;
    if (king_sq[WHITE] == SQ_NONE || king_sq[BLACK] == SQ_NONE) return false;
    if (squares[king_sq[WHITE]] != W_KING || squares[king_sq[BLACK]] != B_KING) return false;
    if ((by_color[WHITE] & by_color[BLACK]) != 0) return false;
    if ((by_color[WHITE] | by_color[BLACK]) != all_pieces) return false;
    return true;
}

} // namespace tactix
