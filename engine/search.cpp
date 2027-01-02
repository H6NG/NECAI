/**This file has as purpose to find the best moves using the following techniques
 *
 * - Negamax
 * - Alpha-beta pruning
 * - Move ordering (cached best move, then captures)
 * - Quiescence search
 * - Transposition table (cache of positions already searched)
 * - Iterative deepening, with an optional time limit
 * - Null-move pruning and late-move reductions
 * - Eval function
 */

#include "search.h"
#include <limits>
#include <stdexcept>
#include <algorithm>

// 2^19 entries of 24 bytes: 12 MB. Fresh for every Search, so nothing carries over between moves.
static const size_t CACHE_ENTRIES = 1 << 19;

Search::Search(Board& board) : board(board), generator(board), eval(board), cache(CACHE_ENTRIES) {}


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

// The cached best move from an earlier search of this position goes first.
// It's only used if it's in the move list, so a hash collision can't produce an illegal move.
static void move_to_front(std::vector<Move>& moves, int from, int to, int promotion) {
    auto it = std::find_if(moves.begin(), moves.end(), [&](const Move& m) {
        return m.from == from && m.to == to && m.promotion == promotion;
    });
    if (it != moves.end()) std::rotate(moves.begin(), it, it + 1);
}

static void move_to_front(std::vector<Move>& moves, const Move& move) {
    move_to_front(moves, move.from, move.to, move.promotion);
}

// Counts nodes; with a time limit, checks the clock every 1024 nodes.
bool Search::out_of_time() {
    nodes++;
    if (timed && !stopped && (nodes & 1023) == 0 && std::chrono::steady_clock::now() >= deadline) {
        stopped = true;
    }
    return stopped;
}

// Quiescence search: keep searching captures at the leaf to avoid the horizon effect.
// Only captures are searched here, so the full move list is only needed in check to spot mate.
int Search::quiescence(int alpha, int beta) {
    if (out_of_time()) return 0;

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
        if (stopped) return 0;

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
    timed = stopped = false;

    // Iterative deepening: each depth puts the previous depth's best move first, and the
    // cache sorts the moves below it, so the final search prunes far more
    Move best = moves[0];
    for (int d = use_cache ? 1 : depth; d <= depth; d++) {
        best = candidates_at(d, moves, 0, 1).front().move;
        move_to_front(moves, best);
        completed_depth = d;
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
// Returns an empty list if the time ran out before it finished.
std::vector<ScoredMove> Search::candidates_at(int depth, std::vector<Move>& moves, int margin, int k) {
    Move best = moves[0];
    int best_score = std::numeric_limits<int>::min() + 1;

    // Each move's search only has to beat the best score so far, which lets alpha-beta prune.
    for (const auto& move : moves) {
        board.make_move(move);
        int score = -negamax(depth - 1, std::numeric_limits<int>::min() + 1, -best_score);
        board.unmake_move(move);
        if (stopped) return {};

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
        if (stopped) return {};

        if (score >= cutoff) candidates.push_back({move, cutoff});
    }
    return candidates;
}

// Iterative deepening up to `depth`. With time_ms > 0, a depth that runs past the time limit
// is abandoned and the last finished depth's candidates are returned.
std::vector<ScoredMove> Search::candidate_moves(int depth, int margin, int k, int time_ms) {
    auto start = std::chrono::steady_clock::now();
    deadline = start + std::chrono::milliseconds(time_ms);

    std::vector<Move> moves = generator.generate_moves();
    if (moves.empty()) return {};
    order_moves(moves, board);
    stopped = false;

    std::vector<ScoredMove> candidates;
    for (int d = (use_cache || time_ms > 0) ? 1 : depth; d <= depth; d++) {
        timed = time_ms > 0 && d > MIN_DEPTH;
        std::vector<ScoredMove> found = candidates_at(d, moves, margin, k);
        if (stopped) break;

        candidates = found;
        completed_depth = d;
        move_to_front(moves, candidates[0].move);

        // The next depth takes several times longer: don't start it if it can't finish
        auto elapsed = std::chrono::steady_clock::now() - start;
        if (time_ms > 0 && d >= MIN_DEPTH && elapsed > std::chrono::milliseconds(time_ms / 2)) break;
    }
    timed = false;
    return candidates;
}

int Search::negamax(int depth, int alpha, int beta, bool allow_null) {
    if (depth == 0) return quiescence(alpha, beta);
    if (out_of_time()) return 0;

    uint64_t key = board.hash();
    CacheEntry* entry = use_cache ? &cache[key & (CACHE_ENTRIES - 1)] : nullptr;
    bool hit = entry && entry->key == key;

    // Only a score from the same depth is reused, so the cache never changes a result, only
    // how fast it's found. An exact score works for any window; a bound only when it settles it.
    if (hit && entry->depth == depth) {
        if (entry->bound == EXACT) return std::clamp((int)entry->score, alpha, beta);
        if (entry->bound == LOWER && entry->score >= beta) return beta;
        if (entry->bound == UPPER && entry->score <= alpha) return alpha;
    }

    bool in_check = board.is_in_check(board.is_white_turn());

    // Null-move pruning: let the opponent move twice. If a shallower search still scores >= beta,
    // a real move would too, so the position is cut without searching its moves.
    // Not in check (passing would be illegal), never twice in a row, and not with only pawns
    // left, where being forced to move can be what loses (zugzwang).
    if (use_pruning && allow_null && depth >= 3 && !in_check && board.has_non_pawn_material(board.is_white_turn())) {
        int reduction = depth >= 6 ? 3 : 2;
        board.make_null_move();
        int score = -negamax(depth - 1 - reduction, -beta, -beta + 1, false);
        board.unmake_null_move();
        if (stopped) return 0;
        if (score >= beta) return beta;
    }

    std::vector<Move> moves = generator.generate_moves();

    if (moves.empty()) {
        if (in_check) return -99999; // checkmate
        return 0; // stalemate
    }

    order_moves(moves, board);
    if (use_cache && depth < MAX_KILLER_DEPTH) {
        // After the captures (sorted first), in reverse so slot 0 ends up first
        auto quiet = std::find_if(moves.begin(), moves.end(), [](const Move& m) { return m.captured == EMPTY; });
        for (int slot = 1; slot >= 0; slot--) {
            auto it = std::find_if(quiet, moves.end(), [&](const Move& m) {
                return m.from == killers[depth][slot][0] && m.to == killers[depth][slot][1];
            });
            if (it != moves.end()) std::rotate(quiet, it, it + 1);
        }
    }
    if (hit) move_to_front(moves, entry->from, entry->to, entry->promotion);

    int original_alpha = alpha;
    Move best = moves[0];
    Bound bound = UPPER;
    int quiets_searched = 0;
    for (auto& move : moves) {
        bool quiet = move.captured == EMPTY && move.promotion == EMPTY;
        board.make_move(move);

        // Late-move reductions: quiet moves after the first three (hash move and killers come
        // first) are rarely best, so they get a 1-ply-shallower null-window search first.
        // Only if one beats alpha is it searched again at full depth.
        int score;
        bool reduce = use_pruning && quiet && quiets_searched >= 3 && depth >= 3 && !in_check &&
                      !board.is_in_check(board.is_white_turn());
        if (reduce) {
            score = -negamax(depth - 2, -alpha - 1, -alpha);
            if (score > alpha && !stopped) score = -negamax(depth - 1, -beta, -alpha);
        } else {
            score = -negamax(depth - 1, -beta, -alpha);
        }
        board.unmake_move(move);
        if (stopped) return 0;
        if (quiet) quiets_searched++;

        if (score >= beta) {
            if (use_cache && move.captured == EMPTY && depth < MAX_KILLER_DEPTH &&
                !(killers[depth][0][0] == move.from && killers[depth][0][1] == move.to)) {
                killers[depth][1][0] = killers[depth][0][0];
                killers[depth][1][1] = killers[depth][0][1];
                killers[depth][0][0] = move.from;
                killers[depth][0][1] = move.to;
            }
            alpha = beta;
            best = move;
            bound = LOWER;
            break;
        }
        if (score > alpha) {
            alpha = score;
            best = move;
        }
    }
    if (bound == UPPER && alpha > original_alpha) bound = EXACT;

    if (entry) {
        *entry = {key, alpha, (int8_t)depth, bound,
                  (uint8_t)best.from, (uint8_t)best.to, (uint8_t)best.promotion};
    }
    return alpha;
}
