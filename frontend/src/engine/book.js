// Browser port of get_book_move in api/app.py. openings.json is sorted best first
// (make book), so the first line continuing the game is the one the backend would pick.
export function bookMove(openings, movetext) {
  const played = movetext.trim()
  if (!played) return null

  // Match whole moves only, so "O-O" doesn't pick up lines that continue with "O-O-O"
  const line = openings.find((pgn) => pgn.startsWith(played + " "))
  if (!line) return null

  for (const token of line.slice(played.length).split(" ")) {
    if (token && !token.endsWith(".") && token !== "...") return token
  }
  return null
}
