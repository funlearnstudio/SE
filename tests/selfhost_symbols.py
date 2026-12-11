#!/usr/bin/env python3
"""Validate compiler-resolved symbols from the actual selfhost compiler."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
SE = Path(sys.argv[1]).resolve()
NATIVE = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else None
command = [str(NATIVE)] if NATIVE else [str(SE), "run", "selfhost/compiler.se"]
with tempfile.TemporaryDirectory() as tmp:
    src, output = Path(tmp) / "symbol.se", Path(tmp) / "symbols.tsv"
    src.write_text("make twice x:Int -> Int\n    give x * 2\nscore = twice 3\nsay score\n")
    env = dict(os.environ, SE_SELFHOST_TARGET="symbols",
               SE_SELFHOST_SOURCE=str(src), SE_SELFHOST_OUTPUT=str(output))
    result = subprocess.run(command, cwd=ROOT, env=env, capture_output=True, text=True, timeout=180)
    assert result.returncode == 0, result.stderr
    rows = output.read_text().splitlines()
    assert "1\t6\ttwice\tFunction\tInt\tInt" in rows, rows
    assert "1\t12\tx\tInt" in rows, rows
    assert "2\t10\tx\tInt" in rows, rows
    assert "3\t1\tscore\tInt" in rows, rows
    assert "4\t5\tscore\tInt" in rows, rows
print("Selfhost compiler symbol tests passed.")
