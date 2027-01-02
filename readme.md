# `NECAI`
**`Neural-Enhanced Chess AI`**

A chess engine combining a C++ classical search with a PyTorch neural evaluator trained on Stockfish-labeled positions.

---

![NECAI demo](img/demo.png)

---

## How it plays

The bot runs in the player's browser: the C++ engine is compiled to WebAssembly and the neural model runs with `onnxruntime-web`, both in a Web Worker. For each move:

1. **Hardcoded first move** — `1.e4` if NECAI is white from the starting position
2. **Opening book** — looks up the moves played so far in a Lichess opening dataset; if matched, plays the book move
3. **Classical C++ engine** — negamax + alpha-beta + quiescence, searching deeper until 1 second runs out (always at least depth 3); returns the best move plus up to 4 more moves within 30 centipawns of it
4. **Neural eval** — scores the position after each of those candidates and picks the best one for NECAI's side

The engine decides which moves are good enough; the model chooses between them. If the model hasn't loaded yet (or `VITE_MODEL_URL` isn't set), the engine's best move is played and the neural eval shows "—".

If the browser engine fails, the UI falls back to the Flask API, which plays the classical engine at depth 3 and shows the neural eval as display only.

---

## Architecture

```
Player's browser
┌─────────────┐  postMessage  ┌──────────────────────────────────────────┐
│  React UI   │ ────────────► │  Web Worker (frontend/src/engine/)       │
│  (Vite)     │               │  ├─ opening book   (openings.json)       │
└─────────────┘               │  ├─ C++ engine     (WebAssembly)         │
       │                      │  └─ neural eval    (ONNX Runtime)        │
       │ fallback only        └──────────────────────────────────────────┘
       ▼
┌──────────────┐    subprocess    ┌────────────────┐
│  Flask API   │ ───────────────► │  necai_engine  │
│  (api/app.py)│                  │  (C++ binary)  │
└──────────────┘                  └────────────────┘
       │
       ▼
┌──────────────┐
│ PyTorch JIT  │
│ neural eval  │
└──────────────┘
```

| Layer            | Implementation                                                         |
|------------------|------------------------------------------------------------------------|
| Search           | C++ negamax + alpha-beta + quiescence (`engine/search.cpp`)            |
| Classical eval   | C++ heuristic (`evaluator/classical_eval/eval.cpp`)                    |
| Neural eval      | PyTorch ResNet, 6 ResBlocks @ 128 ch, 6.15M params (`evaluator/neural_eval/struct.py`) |
| Move generator   | C++ pseudo-legal + legality filter (`documentation/moves.cpp`)         |
| Opening book     | HuggingFace `h4ng/necai/openings` parquet, PGN-prefix lookup           |
| Browser engine   | C++ → WebAssembly via Emscripten (`engine/wasm_api.cpp`), Web Worker (`frontend/src/engine/`) |
| Browser model    | ONNX export, FP16 weights (12.3 MB), `onnxruntime-web`                 |
| API              | Flask + `python-chess` + gunicorn (`api/app.py`), fallback only        |
| Frontend         | React + Vite + Tailwind (`frontend/`)                                  |

---

## Project layout

```
NECAI/
├── main.cpp                 # C++ engine entry point
├── Makefile                 # Builds necai_engine, top_moves, wasm, model, book
├── necai_engine             # Compiled C++ binary
├── render.yaml              # Render deploy config (backend)
├── api/
│   ├── app.py               # Flask API (move endpoint, opening book, neural eval)
│   └── export_book.py       # Exports the opening book for the browser
├── engine/
│   ├── search.cpp/.h        # Negamax + quiescence + candidate moves
│   ├── wasm_api.cpp         # WebAssembly entry point (necai_search)
│   ├── top_moves.cpp        # Returns top-K classical candidates
│   ├── hybrid_engine.py     # (Experimental) classical candidates → neural rerank
│   └── neural_engine.py     # (Experimental) Python negamax with neural leaves
├── evaluator/
│   ├── classical_eval/      # C++ static eval (material, PSTs, pawn structure, king safety, mobility)
│   └── neural_eval/
│       ├── struct.py        # Model architecture
│       ├── train.py         # Stockfish-supervised training
│       ├── inference.py     # Single-FEN inference
│       ├── fast_inference.py# Batched JIT inference
│       ├── export_jit.py    # TorchScript export
│       └── export_onnx.py   # ONNX export for the browser
├── documentation/           # Board / move generator (C++)
├── database/                # Memoization parquet builders
├── training/                # Game generators (Stockfish self-play)
├── frontend/                # React UI
│   └── src/engine/          # Browser engine: worker, WebAssembly build, book, encoder
├── test/                    # Engine smoke tests
└── timeline.md              # Day-by-day history of the repo
```

---

## Classical search (C++)

- Negamax with alpha-beta pruning (the root narrows the window as it finds better moves)
- Move ordering: cached best move, then captures (MVV-LVA), then killer moves (quiet moves that caused a cutoff at the same depth)
- Transposition table: a 12 MB cache of positions already searched, keyed by a Zobrist hash that `make_move` updates incrementally. It's empty at the start of each move
- Iterative deepening: depth 1, 2, 3, … Each pass puts the previous best move first, and in the browser the search stops at a 1 s time limit (depth 3 always finishes)
- Null-move pruning: if passing the turn still leaves the opponent unable to reach beta at reduced depth, the position is cut. Skipped in check and when only pawns are left (zugzwang)
- Late-move reductions: quiet moves after the first three are searched 1 ply shallower first, and again at full depth only if they look better
- Quiescence search at leaves (extends through captures only, or every move when in check, with checkmate/stalemate detection so a forced mate at the leaf is scored as `-99999` instead of a static eval)
- Static eval combines material, piece-square tables, pawn structure (doubled, isolated), king pawn shield, and mobility differential
- Candidate moves for the neural model: the best move gets an exact score, and every other move gets a cheap null-window test of whether it reaches `best − margin`
- Speed: depth 3 takes about 0.01 s natively (it was 13.7 s before the December 2026 speedup). In 1 s the browser typically reaches depth 4–6 in the middlegame and 8 in simple endgames (on an M-series Mac; slower devices get less)
- `Search::set_cache(false)` and `set_pruning(false)` switch these off, to compare against the plain search

```bash
./necai_engine "<fen>" <depth> [time_ms]
# → {"best_move": "e2e4", "engine_eval": 25, "depth": 4, "game_over": false}
# with time_ms, depth is the maximum and "depth" is how deep it got in time
```

---

## Neural evaluator

### Training data
- Source: [Lichess chess-position-evaluations](https://huggingface.co/datasets/Lichess/chess-position-evaluations) (Stockfish evals at depth ≥ 18)
- ~50M positions, plus ~30K synthetic material-imbalance positions for grounding

### Model
- Input: `18 × 8 × 8` board planes + 8 scalar features (material diff, mobility, castling rights, en-passant, in-check, move counters, bishop-pair flags)
- Backbone: 6 residual blocks @ 128 channels
- Output: scalar in `[-1, 1]` (white's perspective, after `Tanh`)

### Targets
Stockfish centipawns are mapped to `[-1, 1]`:
```python
target = tanh(cp / 600)     # mate → ±1
```

### Training
- Loss: SmoothL1 (Huber)
- Optimizer: AdamW, LR 1e-3, weight decay 1e-4
- Scheduler: ReduceLROnPlateau (factor 0.5, patience 2)
- Early stop: 5 epochs without improvement

```bash
python -m evaluator.neural_eval.train          # stream from HuggingFace
python -m evaluator.neural_eval.train --from-disk
python -m evaluator.neural_eval.export_jit     # produce JIT model for fast inference
```

### Browser model
The browser runs an ONNX copy of the JIT model. Weights are stored as FP16 (12.3 MB instead of 24.6 MB) and cast back to FP32, so the math is unchanged: on 500 test positions the max difference from the `.pt` model is 0.0004, and every eval has the same sign.

```bash
make model                       # necai_eval_jit.pt → frontend/public/models/necai_eval.onnx
make model PT=path/to/new.pt     # export a different model
```

The `.onnx` file is git-ignored. In production it's downloaded from Hugging Face: set `VITE_MODEL_URL` on the frontend to its `resolve/main/...` URL. A model with different inputs also needs `frontend/src/engine/encode.js` updated (it's a JS port of `board_to_tensor_and_scalars` in `struct.py`).

---

## Building

```bash
make                  # builds necai_engine
make top_moves        # builds optional candidate generator (used by hybrid_engine)
make wasm             # builds frontend/src/engine/necai_engine.js (needs Emscripten: brew install emscripten)
make book             # exports the opening book to frontend/src/engine/openings.json
make model            # exports the neural model to ONNX for the browser
```

`necai_engine.js` and `openings.json` are committed, so the frontend builds without Emscripten. Rebuild them after changing the C++ engine or the opening book.

Python deps:
```bash
uv sync
```

Frontend:
```bash
cd frontend && npm install && npm run dev
```

API:
```bash
python api/app.py     # serves on :5001
```

Tests:
```bash
bash test/test_engine.sh
```

---

## Deployment

Both parts are on Render and redeploy when `master` is pushed:

- **Backend** (`necai-backend`, from `render.yaml`): gunicorn serving `api/app.py`, with `ENGINE_DEPTH` (default 3). Python deps come from `requirements.txt`, exported from `uv.lock` with `uv export --no-dev --no-hashes --format requirements-txt -o requirements.txt`.
- **Frontend**: static site built from `frontend/`, with `VITE_API_URL` (backend URL) and `VITE_MODEL_URL` (ONNX model URL).

Since moves are computed in the player's browser, the backend's free tier no longer limits how many people can play at once.

---

## Decision pipeline

### Browser (`frontend/src/engine/engine.worker.js`)

1. Hardcoded `1.e4` if NECAI is white from the start position
2. Opening book lookup against the moves played so far
3. WebAssembly engine with a 1 s time limit (at least depth 3): best move + up to 4 candidates within 30 cp
4. Neural eval of the current position and of each candidate's resulting position
5. Play the candidate the model rates best for NECAI's side (the engine's best move if the model isn't loaded)

### API fallback (`api/app.py` → `/move`)

1. Validate the incoming FEN — return immediately on game-over
2. Hardcoded `1.e4` if NECAI is white from the start position
3. Opening book lookup against the current PGN
4. Classical C++ engine at `ENGINE_DEPTH` (default 3) if no book match
5. Compute neural eval of the current position (display only)
6. Return chosen move + both evals to the UI

---

## Stack

| Layer           | Tool                          |
|-----------------|-------------------------------|
| Languages       | C++17, Python 3.13, JS        |
| Search          | C++ (hand-written)            |
| ML              | PyTorch + TorchScript JIT, ONNX + onnxruntime-web |
| Chess library   | `python-chess` (Python side), `chess.js` (browser) |
| WebAssembly     | Emscripten                    |
| API             | Flask + flask-cors + gunicorn |
| Frontend        | React + Vite + Tailwind       |
| Hosting         | Render                        |
| Datasets        | Hugging Face Hub              |
| Self-play       | Stockfish 17                  |

---

## Credit

- [Lichess Database](https://database.lichess.org/) — game data and opening explorer
- [Stockfish](https://stockfishchess.org/) — supervision labels
- [Hugging Face](https://huggingface.co/) — dataset hosting

---

## Status

🚧 Active development. See [timeline.md](timeline.md) for the day-by-day history.
- Classical search: functional and fast (1 s per move in the browser, typically depth 4–6), with quiescence checkmate detection in place. The UI shows the depth each move reached
- Neural evaluator: chooses between the engine's closest candidate moves in the browser; display only in the API fallback. The browser needs the ONNX model hosted on Hugging Face (`VITE_MODEL_URL`)
- Opening book: small (~3.6k named openings); coverage runs out by move 4–5
- Dependencies: no known vulnerabilities as of 2026-12-29 (`pip-audit`, `npm audit`)

## License

[MIT](license)
