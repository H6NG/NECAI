#include <iostream>
#include <string>
#include <vector>
#include <cstdlib>

#include "documentation/board.h"
#include "documentation/moves.h"
#include "engine/search.h"
#include "evaluator/classical_eval/eval.h"
#include "documentation/move.h"

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Usage: ./necai_engine \"<fen>\" <depth> [time_ms]\n";
        return 1;
    }

    std::string fen = argv[1];
    int depth = std::atoi(argv[2]);
    // With a time limit, depth is the maximum: it deepens until the time runs out
    int time_ms = argc > 3 ? std::atoi(argv[3]) : 0;

    if (depth < 1) {
        depth = 1;
    }

    Board board;
    board.load_fen(fen);

    MoveGenerator generator(board);
    std::vector<Move> legal_moves = generator.generate_moves();

    if (legal_moves.empty()) {
        bool in_check = board.is_in_check(board.is_white_turn());

        std::cout << "{";
        std::cout << "\"best_move\": null, ";
        std::cout << "\"game_over\": true, ";
        std::cout << "\"reason\": \"" << (in_check ? "checkmate" : "stalemate") << "\"";
        std::cout << "}\n";

        return 0;
    }

    Search search(board);
    Move best = time_ms > 0 ? search.candidate_moves(depth, 0, 1, time_ms)[0].move : search.best_move(depth);

    Eval eval(board);
    int current_eval = eval.evaluate();
    // evaluate() returns score from side-to-move's perspective; flip to
    // White's perspective so the UI can interpret it consistently.
    if (!board.is_white_turn()) current_eval = -current_eval;

    std::cout << "{";
    std::cout << "\"best_move\": \"" << move_to_uci(best) << "\", ";
    std::cout << "\"engine_eval\": " << current_eval << ", ";
    std::cout << "\"depth\": " << search.depth_reached() << ", ";
    std::cout << "\"game_over\": false";
    std::cout << "}\n";

    return 0;
}