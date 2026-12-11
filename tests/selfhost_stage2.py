#!/usr/bin/env python3
"""STRICT stage2/stage3 self-hosting verification (no substitutions).

This intentionally fails until the SE-written compiler can compile its complete
own bundled module graph with the independent C++20 runtime. A green unit/differential
test is not proof of self-hosting. Usage:
    python3 tests/selfhost_stage2.py /absolute/path/to/se

Phase 0 uses the existing production SE executable only to bootstrap the
SE-written compiler once. All subsequent compilation of SE source is performed
by the generated native compiler without calling the production compiler.
"""
from __future__ import annotations

import hashlib
import os
from pathlib import Path
import subprocess
import shutil
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parent.parent
BUNDLE_TOOL = ROOT / "tests" / "selfhost_bundle.py"
HEADER_DIR = ROOT / "selfhost"
CXX = os.environ.get("CXX", "c++")


def invoke(command: list[str], *, env: dict[str, str] | None = None,
           timeout_seconds: int = 180, live: bool = False) -> None:
    label = " ".join(command)
    start = time.monotonic()
    print("SELFHOST STEP BEGIN:", label, flush=True)
    try:
        # Long-running suites must inherit the CI output streams. Capturing
        # both pipes hid all successful cases until the entire suite exited.
        proc = subprocess.run(command, cwd=ROOT, env=env, text=True,
                              stdout=None if live else subprocess.PIPE,
                              stderr=None if live else subprocess.PIPE,
                              timeout=timeout_seconds, check=False)
    except subprocess.TimeoutExpired as exc:
        raise RuntimeError(
            f"SELFHOST STEP TIMEOUT after {time.monotonic() - start:.1f}s "
            f"(limit {timeout_seconds}s): {label}"
        ) from exc
    print(
        f"SELFHOST STEP END: {time.monotonic() - start:.1f}s,"
        f" exit {proc.returncode}: {label}",
        flush=True,
    )
    if proc.returncode:
        raise RuntimeError(
            f"Command failed (exit {proc.returncode}): {label}\n"
            + ("See live test output above." if live else
               f"stdout:\n{proc.stdout[-12000:]}\nstderr:\n{proc.stderr[-12000:]}\n")
        )


def compile_native(generated_cpp: Path, output_binary: Path) -> None:
    # Compile ONLY the generated source and the standalone bootstrap header.
    # No production-SE object files, headers, or static/shared library.
    # The compiler itself emits scientific calls as strings and does not use
    # those kernels. Keep them available to compiled user programs, but do not
    # recompile the entire scientific library into every bootstrap stage.
    invoke([CXX, "-std=c++20", "-O0", "-g0", "-DSE_BOOTSTRAP_NO_SCIENCE=1",
            "-I", str(HEADER_DIR), str(generated_cpp), "-o", str(output_binary)])


def compile_source(native: Path, source: Path, target: Path) -> None:
    env = dict(os.environ)
    env["SE_SELFHOST_SOURCE"] = str(source)
    env["SE_SELFHOST_OUTPUT"] = str(target)
    env["SE_SELFHOST_TARGET"] = "native"
    invoke([str(native)], env=env)
    if not target.is_file() or target.stat().st_size == 0:
        raise RuntimeError(f"Compiler did not emit non-empty C++: {target}")


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify(se: Path, build_only: bool = False) -> None:
    with tempfile.TemporaryDirectory(prefix="se-stage3-") as tmp:
        root = Path(tmp)
        bundled_source = root / "compiler_bundle.se"
        invoke([sys.executable, str(BUNDLE_TOOL), "--output", str(bundled_source)])
        print("BUNDLE SIZE:", bundled_source.stat().st_size, "bytes", flush=True)
        stage1_cpp = root / "stage1.cpp"
        stage2_cpp = root / "stage2.cpp"
        stage3_cpp = root / "stage3.cpp"
        stage4_cpp = root / "stage4.cpp"
        stage1 = root / "stage1"
        stage2 = root / "stage2"
        stage3 = root / "stage3"
        stage0_env = dict(os.environ)
        stage0_env.update(SE_SELFHOST_SOURCE=str(bundled_source),
                          SE_SELFHOST_OUTPUT=str(stage1_cpp), SE_SELFHOST_TARGET="native")

        # Production SE can syntax-check the bundle before the expensive
        # compiler self-translation. This is a real SE parser/typechecker pass.
        if not build_only:
            invoke([str(se), "check", str(bundled_source)])
        # The production native fallback just reconstructs the AST and runs
        # Interpreter::run. Compiling this huge expression first duplicated
        # work without eliminating interpreter overhead (previous CI timeout).
        # Run the actual SE-written driver once in Stage0 instead. The C++ it
        # emits is compiled into an independent executable at Stage1 below.
        stage0_source = root / "stage0-source"
        stage0_source.mkdir()
        for module in HEADER_DIR.glob("*.se"):
            shutil.copy2(module, stage0_source / module.name)
        invoke([str(se), "run", str(stage0_source / "compiler.se")],
               env=stage0_env, timeout_seconds=420)
        if not stage1_cpp.exists():
            raise RuntimeError("Stage0 SE compiler did not generate stage1 C++.")
        print("STAGE1 GENERATED:", stage1_cpp.stat().st_size, "bytes", flush=True)
        compile_native(stage1_cpp, stage1)

        # Stage1 is standalone and must independently compile its own SE source.
        compile_source(stage1, bundled_source, stage2_cpp)
        compile_native(stage2_cpp, stage2)

        if build_only:
            exported = ROOT / "build" / ("se-selfhost.exe" if os.name == "nt" else "se-selfhost")
            shutil.copy2(stage2, exported)
            shutil.copy2(stage2_cpp, exported.with_suffix(".cpp"))
            print("EXPORTED STAGE2 COMPILER (verification skipped):", exported)
            return

        # Stage2 independently recompiles its own SE source to produce Stage3.
        compile_source(stage2, bundled_source, stage3_cpp)
        compile_native(stage3_cpp, stage3)
        compile_source(stage3, bundled_source, stage4_cpp)

        # Compare generated sources rather than platform-specific binary metadata.
        hashes = [digest(stage2_cpp), digest(stage3_cpp), digest(stage4_cpp)]
        if len(set(hashes)) != 1:
            raise RuntimeError(
                "Stage2/3/4 source mismatch (determinism not proven): "
                + ", ".join(hashes)
            )
        # Leave the Stage0-only Python bundle behind: the generated compiler
        # must load its actual source modules and compile the graph directly.
        module_cpp = root / "multifile.cpp"
        module_next_cpp = root / "multifile-next.cpp"
        module_compiler = root / "multifile"
        compile_source(stage3, stage0_source / "compiler.se", module_cpp)
        compile_native(module_cpp, module_compiler)
        compile_source(module_compiler, stage0_source / "compiler.se", module_next_cpp)
        module_hash = digest(module_cpp)
        if module_hash != digest(module_next_cpp):
            raise RuntimeError("Direct multi-file compiler source mismatch")
        print("STAGE2/3/4 GENERATED SOURCE MATCH:", hashes[0], flush=True)
        print("DIRECT MULTI-FILE SOURCE MATCH:", module_hash, flush=True)
        # The final compiler now comes from the real module graph, rather than
        # from a Python-bundled input. Exercise both native and Web backends.
        invoke([sys.executable, str(ROOT / "tests" / "selfhost_differential.py"),
                str(se), str(module_compiler)], timeout_seconds=900, live=True)
        invoke([sys.executable, str(ROOT / "tests" / "selfhost_web.py"),
                str(se), str(module_compiler)], timeout_seconds=180, live=True)
        exported_binary = ROOT / "build" / ("se-selfhost.exe" if os.name == "nt" else "se-selfhost")
        exported_binary.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(module_compiler, exported_binary)
        shutil.copy2(module_cpp, exported_binary.with_suffix(".cpp"))
        print("DIRECT MULTI-FILE SELF-HOSTING VERIFIED:", module_hash)
        print("EXPORTED VERIFIED COMPILER:", exported_binary)
        print("STRICT SELF-HOSTING VERIFIED: Stage2 = Stage3 = Stage4")
        print("No production s_core linked into generated native compilers.")
        print("C++20 source SHA256:", hashes[0])


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3) or (len(sys.argv) == 3 and sys.argv[2] != "--build-only"):
        raise SystemExit("Usage: python3 tests/selfhost_stage2.py /path/to/se")
    se_binary = Path(sys.argv[1]).expanduser().resolve()
    if not se_binary.is_file():
        raise SystemExit(f"SE bootstrap executable not found: {se_binary}")
    try:
        verify(se_binary, build_only=len(sys.argv) == 3)
    except (RuntimeError, subprocess.TimeoutExpired) as exc:
        print("STAGE2/3 NOT VERIFIED:", exc, file=sys.stderr)
        raise SystemExit(1)
