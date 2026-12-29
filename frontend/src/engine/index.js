// Main-thread side of engine.worker.js. browserMove resolves to the same shape as the
// backend's /move response, or null if the browser engine failed (the caller falls back to the API).

let worker = null
let nextId = 0
const pending = new Map()

function startWorker() {
  worker = new Worker(new URL("./engine.worker.js", import.meta.url), { type: "module" })
  worker.onmessage = ({ data }) => {
    if (data.error) console.error("[engine]", data.error)
    pending.get(data.id)?.(data.result ?? null)
    pending.delete(data.id)
  }
  worker.onerror = (e) => {
    console.error("[engine] worker failed:", e.message)
    for (const resolve of pending.values()) resolve(null)
    pending.clear()
    worker = null
  }
}

// Start loading the engine and model before the first move is needed
export function warmUpEngine() {
  if (!worker) startWorker()
}

export function browserMove(fen, movetext, color) {
  warmUpEngine()
  return new Promise((resolve) => {
    const id = nextId++
    pending.set(id, resolve)
    worker.postMessage({ id, fen, movetext, color })
  })
}
