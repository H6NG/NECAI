#pragma once
#include "move.h"
#include "board.h"
#include <vector>

class MoveGenerator {

    //gives you all the possible moves whether it is the best or the worst

    public:
        MoveGenerator(Board& board); //constructor
        std::vector<Move> generate_moves(bool captures_only = false);
        //Filters pseudo-legal moves down to the ones that don't leave our king in check
        void generate_legal_moves(std::vector<Move>& moves, bool captures_only = false);
        //Every move ignoring checks and castling, cheap enough for the mobility eval
        void generate_pseudo_legal(std::vector<Move>& moves, bool captures_only = false);

    private:
        Board& board;
        void generate_pawn_moves(int from, std::vector<Move>& moves, bool captures_only);
        void generate_slides(int from, int first_dir, int last_dir, std::vector<Move>& moves, bool captures_only);
        void generate_steps(int from, const int (&dirs)[8][2], std::vector<Move>& moves, bool captures_only);
        bool add_target(int from, int to, std::vector<Move>& moves, bool captures_only);

        //forgot that castling is a possible move...
        void generate_castling_moves(std::vector<Move>& moves);
};
