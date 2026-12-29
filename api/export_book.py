"""
Export the opening book to JSON for the browser engine (frontend/src/engine/book.js).
Lines are sorted by percentage, best first, so the browser can take the first match.

Usage:
    uv run python api/export_book.py   (or: make book)
"""
import json
from pathlib import Path

import pandas as pd
from huggingface_hub import hf_hub_download

OUT_FILE = Path(__file__).resolve().parent.parent / "frontend" / "src" / "engine" / "openings.json"

parquet_path = hf_hub_download(
    repo_id="h4ng/necai",
    filename="openings/train-00000-of-00001.parquet",
    repo_type="dataset"
)
df = pd.read_parquet(parquet_path).dropna(subset=["percentage"])
df = df.sort_values("percentage", ascending=False, kind="stable")

OUT_FILE.write_text(json.dumps(df["pgn"].tolist()))
print(f"Saved {len(df)} openings to {OUT_FILE} ({OUT_FILE.stat().st_size / 1024:.0f} KB)")
