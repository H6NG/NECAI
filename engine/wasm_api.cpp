// Browser entry point: the WebAssembly build (make wasm) exports this instead of main().
// Returns main.cpp's JSON plus "candidates": moves within `margin` of the best, best first,
// for the neural model to choose between, and "depth": the deepest search finished within time_ms
// (0 = no time limit, search to `depth`).

#include <string>
#include <vector>
#include <emscripten/emscripten.h>

#include "../documentation/board.h"
#include "../documentation/moves.h"
#include "../documentation/move.h"
#include "../evaluator/classical_eval/eval.h"
#include "search.h"

extern "C" EMSCRIPTEN_KEEPALIVE
const char* necai_search(const char* fen, int depth, int margin, int k, int time_ms) {
    static std::string out;

    if (depth < 1) depth = 1;
    if (k < 1) k = 1;

    Board board;
    board.load_fen(fen);

    MoveGenerator generator(board);
    if (generator.generate_moves().empty()) {
        bool in_check = board.is_in_check(board.is_white_turn());
        out = std::string("{\"best_move\": null, \"game_over\": true, \"reason\": \"") +
              (in_check ? "checkmate" : "stalemate") + "\"}";
        return out.c_str();
    }

    Search search(board);
    std::vector<ScoredMove> candidates = search.candidate_moves(depth, margin, k, time_ms);

    // Same as main.cpp: static eval of the current position, from White's perspective
    Eval eval(board);
    int current_eval = eval.evaluate();
    if (!board.is_white_turn()) current_eval = -current_eval;

    out = "{\"best_move\": \"" + move_to_uci(candidates[0].move) + "\", ";
    out += "\"engine_eval\": " + std::to_string(current_eval) + ", ";
    out += "\"depth\": " + std::to_string(search.depth_reached()) + ", ";
    out += "\"game_over\": false, \"candidates\": [";
    for (size_t i = 0; i < candidates.size(); i++) {
        if (i) out += ", ";
        out += "{\"move\": \"" + move_to_uci(candidates[i].move) + "\", \"score\": " +
               std::to_string(candidates[i].score) + "}";
    }
    out += "]}";
    return out.c_str();
}
