/**This file has as purpose to find the best moves using the following techniques
 *
 * - Negamax
 * - Alpha-beta pruning
 * - Move ordering (captures first)
 * - Quiescence search
 * - Eval function
 */

#include "search.h"
#include <limits>
#include <stdexcept>
#include <algorithm>

Search::Search(Board& board) : board(board), generator(board), eval(board) {}


// Captures first, biggest victim taken by the cheapest attacker first (MVV-LVA),
// to improve the alpha-beta cutoff rate.
static void order_moves(std::vector<Move>& moves, const Board& board) {
    static const int VALUE[13] = {0, 1, 3, 3, 5, 9, 20, 1, 3, 3, 5, 9, 20};
    auto key = [&](const Move& m) {
        return m.captured == EMPTY ? -1 : VALUE[m.captured] * 32 - VALUE[board.get_piece(m.from)];
    };
    std::stable_sort(moves.begin(), moves.end(), [&](const Move& a, const Move& b) {
        return key(a) > key(b);
    });
}

// Quiescence search: keep searching captures at the leaf to avoid the horizon effect.
// Only captures are searched here, so the full move list is only needed in check to spot mate.
int Search::quiescence(int alpha, int beta) {
    bool in_check = board.is_in_check(board.is_white_turn());
    std::vector<Move> moves = generator.generate_moves(!in_check);

    if (in_check && moves.empty()) return -99999;

    int stand_pat = eval.evaluate();

    if (stand_pat >= beta) return beta;
    if (stand_pat > alpha) alpha = stand_pat;

    order_moves(moves, board);
    for (auto& move : moves) {
        if (move.captured == EMPTY) continue;

        board.make_move(move);
        int score = -quiescence(-beta, -alpha);
        board.unmake_move(move);

        if (score >= beta) return beta;
        if (score > alpha) alpha = score;
    }

    return alpha;
}

Move Search::best_move(int depth) {
    std::vector<Move> moves = generator.generate_moves();

    if (moves.empty()) {
        throw std::runtime_error("No legal moves");
    }

    if (moves.size() == 1) {
        return moves[0];
    }

    order_moves(moves, board);

    Move best = moves[0];
    int best_score = std::numeric_limits<int>::min() + 1;

    // Each move's search only has to beat the best score so far, which lets alpha-beta prune.
    for (const auto& move : moves) {
        board.make_move(move);
        int score = -negamax(depth - 1, std::numeric_limits<int>::min() + 1, -best_score);
        board.unmake_move(move);

        if (score > best_score) {
            best_score = score;
            best = move;
        }
    }

    return best;
}

// Returns up to K moves sorted by classical score, best first.
std::vector<ScoredMove> Search::top_k_moves(int depth, int k) {
    std::vector<Move> moves = generator.generate_moves();
    std::vector<ScoredMove> scored;
    scored.reserve(moves.size());

    order_moves(moves, board);

    for (const auto& move : moves) {
        board.make_move(move);
        int score = -negamax(
            depth - 1,
            std::numeric_limits<int>::min() + 1,
            std::numeric_limits<int>::max()
        );
        board.unmake_move(move);
        scored.push_back({move, score});
    }

    std::sort(scored.begin(), scored.end(),
              [](const ScoredMove& a, const ScoredMove& b) { return a.score > b.score; });

    if ((int)scored.size() > k) scored.erase(scored.begin() + k, scored.end());
    return scored;
}

// The best move, then up to K-1 more moves scoring at least best - margin, in move order.
// Only the best move's score is exact: the others get a yes/no null-window test against
// that cutoff, which is far cheaper than scoring each one exactly (see top_k_moves).
std::vector<ScoredMove> Search::candidate_moves(int depth, int margin, int k) {
    std::vector<Move> moves = generator.generate_moves();
    order_moves(moves, board);

    Move best = moves[0];
    int best_score = std::numeric_limits<int>::min() + 1;
    for (const auto& move : moves) {
        board.make_move(move);
        int score = -negamax(depth - 1, std::numeric_limits<int>::min() + 1, -best_score);
        board.unmake_move(move);

        if (score > best_score) {
            best_score = score;
            best = move;
        }
    }

    std::vector<ScoredMove> candidates = {{best, best_score}};
    int cutoff = best_score - margin;
    for (const auto& move : moves) {
        if ((int)candidates.size() >= k) break;
        if (move.from == best.from && move.to == best.to && move.promotion == best.promotion) continue;

        // Null window around the cutoff: the score comes back >= cutoff only if the move reaches it
        board.make_move(move);
        int score = -negamax(depth - 1, -cutoff, -cutoff + 1);
        board.unmake_move(move);

        if (score >= cutoff) candidates.push_back({move, cutoff});
    }
    return candidates;
}

int Search::negamax(int depth, int alpha, int beta) {
    if (depth == 0) return quiescence(alpha, beta);

    std::vector<Move> moves = generator.generate_moves();

    if (moves.empty()) {
        if (board.is_in_check(board.is_white_turn())) return -99999; // checkmate
        return 0; // stalemate
    }

    order_moves(moves, board);

    for (auto& move : moves) {
        board.make_move(move);
        int score = -negamax(depth - 1, -beta, -alpha);
        board.unmake_move(move);

        if (score >= beta) return beta;
        if (score > alpha) alpha = score;
    }
    return alpha;
}
