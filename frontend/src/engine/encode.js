import { Chess } from "chess.js"

// Port of board_to_tensor_and_scalars in evaluator/neural_eval/struct.py: a model with
// different inputs needs both updated. Returns an 18x8x8 board tensor and 8 scalars.

const CHANNEL = { p: 0, n: 1, b: 2, r: 3, q: 4, k: 5 }
const PIECE_VALUES = { p: 100, n: 320, b: 330, r: 500, q: 900, k: 0 }

const fill = (board, channel) => board.fill(1, channel * 64, channel * 64 + 64)

export function encodePosition(fen) {
  const game = new Chess(fen)
  const [, turn, , ep, halfmove, fullmove] = fen.split(" ")
  const board = new Float32Array(18 * 64)
  const material = { w: 0, b: 0 }
  const bishops = { w: 0, b: 0 }

  // chess.js lists rank 8 first; the model's row 0 is rank 1, like python-chess
  game.board().forEach((rank, i) =>
    rank.forEach((piece, col) => {
      if (!piece) return
      const channel = CHANNEL[piece.type] + (piece.color === "b" ? 6 : 0)
      board[channel * 64 + (7 - i) * 8 + col] = 1
      material[piece.color] += PIECE_VALUES[piece.type]
      if (piece.type === "b") bishops[piece.color]++
    }),
  )

  if (turn === "w") fill(board, 12)
  const white = game.getCastlingRights("w")
  const black = game.getCastlingRights("b")
  if (white.k) fill(board, 13)
  if (white.q) fill(board, 14)
  if (black.k) fill(board, 15)
  if (black.q) fill(board, 16)
  if (ep && ep !== "-") board[17 * 64 + (Number(ep[1]) - 1) * 8 + (ep.charCodeAt(0) - 97)] = 1

  // Opponent mobility: same position with the other side to move (no en passant, as in python-chess)
  const flipped = fen.split(" ")
  flipped[1] = turn === "w" ? "b" : "w"
  flipped[3] = "-"
  const opponent = new Chess(flipped.join(" "), { skipValidation: true })

  const scalars = new Float32Array([
    (material.w - material.b) / 4000,
    game.moves().length / 100,
    opponent.moves().length / 100,
    game.inCheck() ? 1 : 0,
    Math.min(Number(fullmove), 100) / 100,
    Math.min(Number(halfmove), 100) / 100,
    bishops.w >= 2 ? 1 : 0,
    bishops.b >= 2 ? 1 : 0,
  ])

  return { board, scalars }
}
