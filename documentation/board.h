#pragma once
#include <string>
#include <array>
#include <cstdint>
#include "move.h"

class Board {

    public: 

        Board(); //it's own constructor I've decided to do OOP
        void load_fen(const std::string& fen);
        std::string to_fen() const;
        bool is_white_turn() const;
        Piece get_piece(int index) const; 
        int get_en_passant() const; 
        bool get_castling_wk() const; 
        bool get_castling_wq() const; 
        bool get_castling_bk() const; 
        bool get_castling_bq() const; 

        //pushes moves to vector<StateBoard> history from both players
        void make_move(const Move& move);
        void unmake_move(const Move& move);
        //"Pass": the other side moves twice. Only for null-move pruning in the search
        void make_null_move();
        void unmake_null_move();
        bool has_non_pawn_material(bool is_white) const;
        bool is_in_check(bool is_white) const;
        bool is_square_attacked(int square, bool by_white) const;
        void flip_turn();
        //Zobrist key of the position (pieces, side to move, castling, en passant), for the search cache
        uint64_t hash() const { return hash_key; }
        uint64_t compute_hash() const; //from scratch, to check the incremental one

    private: 

        std::array<Piece,64> squares; //my int arr[]
        bool white_turn; 
        bool castle_wk; 
        bool castle_wq; 
        bool castle_bk; 
        bool castle_bq; 
        int en_passant; 
        int halfmove; 
        int fullmove;
        int king_square[2] = {-1, -1}; //[0] white, [1] black, so is_in_check doesn't scan the board
        uint64_t hash_key = 0; //updated by make_move, restored by unmake_move

        //helper func 
        void parse_pieces(const std::string& board_part); 
        void parse_turn(const std::string& turn_part); 
        void parse_castling(const std::string& castle_part); 
        void parse_en_passant(const std::string& ep_part); 
        void parse_halfmove(const std::string& hm_part); 
        void parse_fullmove(const std::string& fm_part);
        void checkRep(); 

        struct BoardState {

            int en_passant; 
            bool castle_wk;
            bool castle_wq; 
            bool castle_bk; 
            bool castle_bq;
            int halfmove;
            uint64_t hash_key;

        };
        //std::vector<BoardState> history; 
        // change it for a better space complexity O(1) instead of O(n) from std::vector
        std::array<BoardState, 1024> history; //1024 slots just to be safe.
        int history_size = 0;

}; 