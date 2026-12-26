#pragma once

enum Piece {
    EMPTY = 0,
    WHITE_PAWN = 1, WHITE_KNIGHT = 2, WHITE_BISHOP = 3,
    WHITE_ROOK = 4, WHITE_QUEEN = 5,  WHITE_KING = 6,
    BLACK_PAWN = 7, BLACK_KNIGHT = 8, BLACK_BISHOP = 9,
    BLACK_ROOK = 10, BLACK_QUEEN = 11, BLACK_KING = 12
};

inline bool is_white_piece(Piece p) { return p >= WHITE_PAWN && p <= WHITE_KING; }

// Square reached by moving (file_step, row_step) from sq, or -1 if that leaves the board.
// Rows count down from rank 8, so row_step = -1 moves toward rank 8 (white's forward).
inline int shift(int sq, int file_step, int row_step) {
    int file = sq % 8 + file_step, row = sq / 8 + row_step;
    return (file < 0 || file > 7 || row < 0 || row > 7) ? -1 : row * 8 + file;
}

// {file_step, row_step}. First four are orthogonal (rook), last four diagonal (bishop).
static const int KING_DIRS[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
static const int KNIGHT_DIRS[8][2] = {{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
