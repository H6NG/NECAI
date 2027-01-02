// Picks the bot's move in the browser, off the main thread: hardcoded first move, then the
// opening book, then the WebAssembly engine, with the neural model choosing between the
// engine's closest candidates. Mirrors /move in api/app.py.
import { Chess } from "chess.js"
import * as ort from "onnxruntime-web/wasm"
import ortWasmUrl from "onnxruntime-web/ort-wasm-simd-threaded.wasm?url"
import createEngine from "./necai_engine.js"
import openings from "./openings.json"
import { bookMove } from "./book.js"
import { encodePosition } from "./encode.js"

const MAX_DEPTH = 8
const TIME_LIMIT_MS = 1000 // deepens until this runs out, but always finishes depth 4
const MARGIN = 30 // centipawns: the model only chooses between moves this close to the best
const CANDIDATES = 5
const MODEL_URL = import.meta.env.VITE_MODEL_URL ?? "/models/necai_eval.onnx"
const STARTING_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"

const search = createEngine().then((engine) =>
  engine.cwrap("necai_search", "string", ["string", "number", "number", "number", "number"]),
)

// The model is optional and downloads in the background: until it's ready (or if it
// fails to load), the engine's best move is played and no neural eval is shown.
ort.env.wasm.numThreads = 1
ort.env.wasm.wasmPaths = { wasm: ortWasmUrl }
let model = null
ort.InferenceSession.create(MODEL_URL)
  .then((session) => { model = session })
  .catch((e) => console.warn("[engine] neural model unavailable:", e))

// Model evals from White's perspective, or null while the model isn't loaded
async function evaluate(fens) {
  if (!model) return null
  const board = new Float32Array(fens.length * 18 * 64)
  const scalars = new Float32Array(fens.length * 8)
  fens.forEach((fen, i) => {
    const encoded = encodePosition(fen)
    board.set(encoded.board, i * 18 * 64)
    scalars.set(encoded.scalars, i * 8)
  })
  const output = await model.run({
    board: new ort.Tensor("float32", board, [fens.length, 18, 8, 8]),
    scalars: new ort.Tensor("float32", scalars, [fens.length, 8]),
  })
  return output.eval.data
}

const toMove = (uci) => ({ from: uci.slice(0, 2), to: uci.slice(2, 4), promotion: uci[4] })

function played(fen, uci) {
  const game = new Chess(fen)
  const move = game.move(toMove(uci))
  return { san: move.san, fen: game.fen() }
}

async function chooseMove({ fen, movetext, color }) {
  if (fen === STARTING_FEN && color === "white") {
    const evals = await evaluate([fen])
    return { move_uci: "e2e4", move: "e4", source: "hardcoded", engine_eval: null, model_eval: evals?.[0] ?? null }
  }

  const san = bookMove(openings, movetext)
  if (san) {
    try {
      const move = new Chess(fen).move(san)
      const evals = await evaluate([fen])
      return { move_uci: move.lan, move: move.san, source: "opening_book", engine_eval: null, model_eval: evals?.[0] ?? null }
    } catch {
      // not playable here: fall through to the engine
    }
  }

  const result = JSON.parse((await search)(fen, MAX_DEPTH, MARGIN, CANDIDATES, TIME_LIMIT_MS))
  if (result.game_over) return result

  const candidates = result.candidates.map((c) => ({ ...c, ...played(fen, c.move) }))
  const evals = await evaluate([fen, ...candidates.map((c) => c.fen)])

  // evals[0] is the current position, evals[i + 1] the position after candidate i
  let chosen = 0
  let source = "engine"
  if (evals && candidates.length > 1) {
    const sign = color === "white" ? 1 : -1
    for (let i = 1; i < candidates.length; i++) {
      if (sign * evals[i + 1] > sign * evals[chosen + 1]) chosen = i
    }
    source = "engine + model"
  }

  return {
    move_uci: candidates[chosen].move,
    move: candidates[chosen].san,
    source,
    engine_eval: result.engine_eval,
    model_eval: evals ? evals[0] : null,
    depth: result.depth,
    game_over: false,
  }
}

self.onmessage = async ({ data }) => {
  try {
    self.postMessage({ id: data.id, result: await chooseMove(data) })
  } catch (e) {
    self.postMessage({ id: data.id, error: String(e) })
  }
}
