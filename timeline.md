# NECAI timeline

Day-by-day history of the repo, from the first commit. Only days with commits are listed. Built from `git log`; short hashes point to the main commits of each day.

---

## 2025: first prototype

### 2025-04-09: first commit
- Repo created with a README (`72f5654`).
- First engine attempt in Python (`core-engine.py`), plus SVG piece images.
- Python was too slow ("trop lent avec python", `a60468f`), which led to the switch to C++.

### 2025-04-10
- README update.

### 2025-04-11: move to C++
- First C++ files: `chessboard.cpp`, `algorithm.cpp`, `piece_counting.cpp`, `main.cpp`.
- Repo cleanup: stopped tracking `.vscode`, `.DS_Store` and `.dSYM` debug folders; added a Python venv and `.gitignore` rules.

### 2025-04-15
- Engine work on `chessboard.cpp`, plus a `chesstest.cpp` test program.

### 2025-04-16
- First move generator: `possible_moves.cpp`.

### 2025-04-17
- Board swapping and resetting, plus `whoisplaying.cpp` to track the side to move.
- More move generation work.

### 2025-04-19
- Split move generation into one file per colour (`PossibleMoves/pmw.cpp`, `pmb.cpp`).
- Last commit before an 11-month break.

---

## 2026: rewrite

### 2026-03-17: restructure
- Repo restructured into `engine/` and `api/`, with a Python board, move generator, search and model.
- New README, MIT license, overview.
- Started uploading data to Hugging Face.

### 2026-03-18
- New C++ board implementation, organised with classes ("adding OOP to my chess ai").

### 2026-03-19: board done
- Board set up from a FEN string.
- `checkRep` invariant checks and exceptions, for API safety later.
- `Move` became a struct and `Piece` an object instead of plain numbers.
- Constant-space board storage.
- Move generation started, beginning with pawn moves.

### 2026-03-20: move generation
- King, queen, rook and knight move generation.
- `make_move` / `unmake_move` for the search.
- Castling rights and castling move generation.
- Fixed `#include` loops.

### 2026-03-21: first search and eval
- `unmake_move` finished; move lists moved from `vector` to a fixed array.
- Make/unmake used to filter out illegal moves.
- First search and evaluation, with some backtesting.
- First API and README.
- An API key was committed by mistake; it was revoked and no longer works (`64251d9`).

### 2026-03-22
- Test mode and a model test script.

### 2026-03-24
- Model work started (kept out of git until ready), plus `model/train.py`.
- First CI workflow.
- Frontend started.

### 2026-03-27: frontend v1
- React + Vite frontend template with piece images, then v1 of the UI (`556a015`).

### 2026-04-03
- All components connected through the API (`03b0a3f`), with new endpoints.

### 2026-04-05
- Model inference code; `is_in_check` still had a bug.

### 2026-04-06: benchmarks and Stockfish
- Latency tests and benchmarks.
- Stockfish binary added through Git LFS, with game generators (`playandlearn/`, later `training/`) for self-play data.

### 2026-05-05
- `dev` branch created; cleanup and engine restructure.
- `milestones.md` added.

### 2026-05-06: final layout
- Code moved into its current layout: `documentation/` (board, moves), `engine/` (search), `database/`, `Makefile`.
- Fixed LFS tracking for `training/stockfish` after the rename.
- Neural eval training started.

### 2026-05-07: neural and classical eval
- Neural model trained (`d98b6b1`), with `evaluator/neural_eval/` (architecture, training, inference, JIT export) and `evaluator/classical_eval/`.
- Experimental `hybrid_engine.py`, `neural_engine.py` and `top_moves.cpp`.
- New UI.

### 2026-05-08
- Final touches: demo image, README, engine test script `test/test_engine.sh`, `requirements.txt`.

### 2026-05-26 and 2026-06-02
- Dependabot bumped `urllib3` 2.6.3 → 2.7.0 (PR #7, merged on 06-02).

### 2026-07-25
- Renamed parts of the project, merged `dev` into `master`, stopped tracking build artifacts.

### 2026-07-26: Render deploy
- Backend prepared for Render (`520048e`): gunicorn, `ENGINE_DEPTH` env var (default 3, since depth 4 would time out on the free tier), `/health` endpoint, `VITE_API_URL` in the frontend.
- `render.yaml` limited to the backend; Python version pinned with `.python-version`.

### 2026-10-24
- Switched Python deps to `uv` (`pyproject.toml`, `uv.lock`); stopped tracking `.DS_Store`.

### 2026-12-23
- Bumped Dependabot-flagged deps: aiohttp, idna, pygments, requests, cross-spawn (`346d4a7`). Merged `dev`.

### 2026-12-25: engine speedup
- Depth-3 search went from 13.7 s to 0.01 s (`8af40ad`):
  - the root narrows the alpha-beta window as it finds better moves (before, nothing was pruned at the root);
  - one move generator pass for all pieces (perft-verified on 6 positions);
  - king squares tracked on the board, so check detection doesn't scan the board;
  - quiescence generates captures only (all moves when in check);
  - MVV-LVA capture ordering; mobility counted from pseudo-legal moves.
- Makefile tracks header dependencies.

### 2026-12-26: opening book fix
- Merged `engine-speedup`.
- Restored `requirements.txt` (exported from `uv.lock`) so the Render build works again (`ec6e46c`).
- Fixed the opening book never matching (`11158c0`): the frontend sent PGN headers and a `*` result, and lost the move history when copying the game. It now sends clean movetext like `1. e4 e5 2. Nf3`, and the backend matches whole moves only.

### 2026-12-29: browser engine and security updates
- The bot now runs in the player's browser (`f59f7fd`):
  - C++ engine compiled to WebAssembly with Emscripten (`engine/wasm_api.cpp`, `make wasm`), at depth 4;
  - new candidate search: the best move plus up to 4 moves within 30 cp, and the neural model picks between them;
  - model exported to ONNX with FP16 weights (12.3 MB) for `onnxruntime-web` (`make model`);
  - opening book and board encoder ported to JS (`make book`);
  - everything runs in a Web Worker; the Flask API stays as a fallback.
  - So the backend's free tier no longer limits how many people can play at once.
- Updated all dependencies with known vulnerabilities (`6ccc0dc`): Python (aiohttp, filelock, urllib3, setuptools, certifi, anyio, werkzeug, torch 2.11 → 2.13, multidict, fsspec, datasets, yarl) and npm (vite, postcss, nanoid, source-map-js). `pip-audit` and `npm audit` now report none.
- README updated and this timeline added.

### 2026-12-31: search cache and time limit
- Cleanup: untracked `__pycache__` and `.DS_Store` files; updated a stale depth comment in `api/app.py` (`b42f02c`).
- Search cache and time limit (`819ba34`):
  - Zobrist hashing on the board, updated incrementally by `make_move` (checked against a full recompute on 7.6M positions);
  - 12 MB transposition table. Scores are reused only from the same depth, so on 150 test positions the best scores match the old search exactly at depths 3–5;
  - killer moves for move ordering;
  - iterative deepening with a 1 s time limit in the browser (always finishing depth 3), and the UI shows the depth reached.
  - Depth 4: 1.5× faster, worst case 1.51 s → 0.60 s. Depth 5: 1.8× faster, worst case 11.1 s → 5.0 s.
- Reviewed by an independent agent: no wrong scores; one latent bug (the stop flag wasn't reset between searches) fixed before merging.

### 2027-01-01: null-move pruning and late-move reductions
- The CLI engine takes an optional time limit and reports the depth reached, so versions can be compared at equal time.
- Null-move pruning and late-move reductions:
  - in a 100-game match at 100 ms per move against the previous version, from 50 book openings with colours swapped: 32 wins, 55 draws, 13 losses (59.5%, about +67 Elo);
  - average depth at 100 ms went from 4.1 to 4.8; in the browser's 1 s, middlegames reach depth 4–6 instead of 3–4.
