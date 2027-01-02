#pragma once
#include <vector>
#include <chrono>
#include <cstdint>
#include "../documentation/board.h"
#include "../documentation/moves.h"
#include "../evaluator/classical_eval/eval.h"

struct ScoredMove {
    Move move;
    int score;
};

class Search {

    public:

        Search(Board& board);
        Move best_move(int depth);
        std::vector<ScoredMove> top_k_moves(int depth, int k);
        //time_ms > 0 stops deepening when the time runs out, but always finishes MIN_DEPTH
        std::vector<ScoredMove> candidate_moves(int depth, int margin, int k, int time_ms = 0);

        int depth_reached() const { return completed_depth; }
        long node_count() const { return nodes; }
        void set_cache(bool enabled) { use_cache = enabled; } //off = the old search: no cache, killers or deepening
        void set_pruning(bool enabled) { use_pruning = enabled; } //null-move pruning and late-move reductions

        static const int MIN_DEPTH = 4; //worst case ~0.5 s natively on the test positions

    private:

        Board& board;
        MoveGenerator generator;
        Eval eval;

        //Transposition table: results of positions already searched, keyed by Board::hash()
        enum Bound : uint8_t { EXACT, LOWER, UPPER };
        struct CacheEntry {
            uint64_t key = 0;
            int32_t score = 0;
            int8_t depth = -1;
            Bound bound = EXACT;
            uint8_t from = 0, to = 0, promotion = 0; //best move, tried first next time
        };
        std::vector<CacheEntry> cache;
        bool use_cache = true;
        bool use_pruning = true;

        //Killer moves: quiet moves that caused a cutoff at this depth, tried right after captures
        static const int MAX_KILLER_DEPTH = 64;
        uint8_t killers[MAX_KILLER_DEPTH][2][2] = {}; //[depth][slot][from, to]

        long nodes = 0;
        int completed_depth = 0;
        bool timed = false;
        bool stopped = false; //out of time: every search below returns at once, result discarded
        std::chrono::steady_clock::time_point deadline;

        int negamax(int depth, int alpha, int beta, bool allow_null = true);
        int quiescence(int alpha, int beta);
        std::vector<ScoredMove> candidates_at(int depth, std::vector<Move>& moves, int margin, int k);
        bool out_of_time();

};
