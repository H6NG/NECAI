/**
 * Board index layout (rank 8 at top, a-file on left):
 *
 *  Rank 8 →  0  1  2  3  4  5  6  7
 *  Rank 7 →  8  9 10 11 12 13 14 15
 *  Rank 6 → 16 17 18 19 20 21 22 23
 *  Rank 5 → 24 25 26 27 28 29 30 31
 *  Rank 4 → 32 33 34 35 36 37 38 39
 *  Rank 3 → 40 41 42 43 44 45 46 47
 *  Rank 2 → 48 49 50 51 52 53 54 55
 *  Rank 1 → 56 57 58 59 60 61 62 63
 *             a  b  c  d  e  f  g  h
 */

#include "moves.h"
#include <vector>

MoveGenerator::MoveGenerator(Board& board) : board(board){}

std::vector<Move> MoveGenerator::generate_moves(bool captures_only){

    std::vector<Move> moves; 
    generate_legal_moves(moves, captures_only);
    return moves;
}

//Pushes from->to if the target is empty or an enemy; returns true if the square was empty (a slider can keep going)
bool MoveGenerator::add_target(int from, int to, std::vector<Move>& moves, bool captures_only){

    Piece target = board.get_piece(to);
    if (target == EMPTY) {
        if (!captures_only) moves.emplace_back(from, to);
        return true;
    }
    if (is_white_piece(target) != board.is_white_turn()) moves.emplace_back(from, to, EMPTY, target);
    return false;
}

void MoveGenerator::generate_pawn_moves(int from, std::vector<Move>& moves, bool captures_only){

    //Possibility 1: pawn moves forward one square
    //Possibility 2: pawn moves forward two squares from starting rank
    //Possibility 3: Diagonal Captures
    //Possibility 4: Promotion then 4 new promotions are possible with diagonal captures or moving forward
    //Possibility 5: En-passant

    static const Piece PROMOTIONS[2][4] = {
        {WHITE_QUEEN, WHITE_ROOK, WHITE_BISHOP, WHITE_KNIGHT},
        {BLACK_QUEEN, BLACK_ROOK, BLACK_BISHOP, BLACK_KNIGHT}
    };
    bool is_white = board.is_white_turn();
    int forward = is_white ? -1 : +1;

    auto push = [&](int to, Piece captured) {
        if (to < 8 || to > 55) {
            for (Piece promo : PROMOTIONS[is_white ? 0 : 1]) moves.emplace_back(from, to, promo, captured);
        } else {
            moves.emplace_back(from, to, EMPTY, captured);
        }
    };

    int one = shift(from, 0, forward);
    if (!captures_only && one >= 0 && board.get_piece(one) == EMPTY) {
        push(one, EMPTY);
        int two = shift(from, 0, 2 * forward);
        if (from / 8 == (is_white ? 6 : 1) && board.get_piece(two) == EMPTY) moves.emplace_back(from, two);
    }

    for (int side : {-1, +1}) {
        int to = shift(from, side, forward);
        if (to < 0) continue;
        Piece target = board.get_piece(to);
        if (target != EMPTY && is_white_piece(target) != is_white) push(to, target);
        else if (to == board.get_en_passant()) {
            moves.emplace_back(from, to, EMPTY, is_white ? BLACK_PAWN : WHITE_PAWN, true);
        }
    }
}

//Bishops, rooks and queens: walk each direction in KING_DIRS[first_dir..last_dir) until blocked
void MoveGenerator::generate_slides(int from, int first_dir, int last_dir, std::vector<Move>& moves, bool captures_only){

    for (int d = first_dir; d < last_dir; d++) {
        int to = shift(from, KING_DIRS[d][0], KING_DIRS[d][1]);
        while (to >= 0 && add_target(from, to, moves, captures_only)) {
            to = shift(to, KING_DIRS[d][0], KING_DIRS[d][1]);
        }
    }
}

//Knights and kings: one hop in each direction
void MoveGenerator::generate_steps(int from, const int (&dirs)[8][2], std::vector<Move>& moves, bool captures_only){

    for (const auto& dir : dirs) {
        int to = shift(from, dir[0], dir[1]);
        if (to >= 0) add_target(from, to, moves, captures_only);
    }
}

void MoveGenerator::generate_pseudo_legal(std::vector<Move>& moves, bool captures_only){

    bool is_white = board.is_white_turn();

    for (int from = 0; from < 64; from++) {
        Piece p = board.get_piece(from);
        if (p == EMPTY || is_white_piece(p) != is_white) continue;

        switch (p) {
            case WHITE_PAWN:   case BLACK_PAWN:   generate_pawn_moves(from, moves, captures_only); break;
            case WHITE_KNIGHT: case BLACK_KNIGHT: generate_steps(from, KNIGHT_DIRS, moves, captures_only); break;
            case WHITE_BISHOP: case BLACK_BISHOP: generate_slides(from, 4, 8, moves, captures_only); break;
            case WHITE_ROOK:   case BLACK_ROOK:   generate_slides(from, 0, 4, moves, captures_only); break;
            case WHITE_QUEEN:  case BLACK_QUEEN:  generate_slides(from, 0, 8, moves, captures_only); break;
            case WHITE_KING:   case BLACK_KING:   generate_steps(from, KING_DIRS, moves, captures_only); break;
            default: break;
        }
    }
}

void MoveGenerator::generate_castling_moves(std::vector<Move>& moves){
    bool is_white = board.is_white_turn();

    // Castling is illegal if the king starts in check.
    if (board.is_in_check(is_white)) {
        return;
    }

    auto king_step_is_safe = [&](int from, int to) {
        board.make_move(Move(from, to));
        bool safe = !board.is_in_check(!board.is_white_turn());
        board.unmake_move(Move(from, to));
        return safe;
    };

    if (is_white) {
        if (board.get_castling_wk()) {
            if (board.get_piece(61) == EMPTY &&
                board.get_piece(62) == EMPTY &&
                king_step_is_safe(60, 61)) {
                moves.push_back(Move(60, 62, EMPTY, EMPTY, false, true));
            }
        }
        if (board.get_castling_wq()) {
            if (board.get_piece(57) == EMPTY &&
                board.get_piece(58) == EMPTY &&
                board.get_piece(59) == EMPTY &&
                king_step_is_safe(60, 59)) {
                moves.push_back(Move(60, 58, EMPTY, EMPTY, false, true));
            }
        }
    }
    else{

        if (board.get_castling_bk()) {
            if (board.get_piece(5) == EMPTY &&
                board.get_piece(6) == EMPTY &&
                king_step_is_safe(4, 5)) {
                moves.push_back(Move(4, 6, EMPTY, EMPTY, false, true));
            }
        }
        
        if (board.get_castling_bq()) {
            if (board.get_piece(1) == EMPTY &&
                board.get_piece(2) == EMPTY &&
                board.get_piece(3) == EMPTY &&
                king_step_is_safe(4, 3)) {
                moves.push_back(Move(4, 2, EMPTY, EMPTY, false, true));
            }
        }
    }
}

void MoveGenerator::generate_legal_moves(std::vector<Move>& moves, bool captures_only){
    std::vector<Move> pseudo_legal;
    pseudo_legal.reserve(64);

    generate_pseudo_legal(pseudo_legal, captures_only);
    if (!captures_only) generate_castling_moves(pseudo_legal);

    bool is_white = board.is_white_turn();
    for (auto& move : pseudo_legal) {
        board.make_move(move);
        if (!board.is_in_check(is_white)) {
            moves.push_back(move);
        }
        board.unmake_move(move);
    }
}
