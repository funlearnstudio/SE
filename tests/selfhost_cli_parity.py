#!/usr/bin/env python3
"""Compare the actual independent frontend with the public production CLI."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

SE=Path(sys.argv[1]).resolve()
NATIVE=Path(sys.argv[2]).resolve()
ROOT=Path(__file__).resolve().parent.parent
env=dict(os.environ, SE_SELFHOST_COMPILER=str(NATIVE), SE_NATIVE_OPT="0", NO_COLOR="1")
env.pop("SE_BACKEND",None)

def invoke(backend,*args,stdin=""):
    cmd=[str(SE),"--backend",backend,*map(str,args)]
    result=subprocess.run(cmd,cwd=ROOT,env=env,input=stdin,text=True,capture_output=True,timeout=180)
    return (result.returncode,result.stdout,result.stderr)

def compare(*args,stdin=""):
    expected=invoke("cpp",*args,stdin=stdin)
    actual=invoke("selfhost",*args,stdin=stdin)
    assert actual==expected,(args,expected,actual)
    print("PASS exact CLI:",*args,flush=True)

with tempfile.TemporaryDirectory() as directory:
    root=Path(directory)
    path=root/"fixture.se"
    compare("--version")
    compare("help")
    compare("explain","make")
    path.write_text("x = 2\nsay x + 3\n")
    compare("check",path)
    compare("run",path)
    compare("fmt","--check",path)
    compare("symbols",path)
    for source in [
        'if true\n  say "bad"\n',
        'say "unterminated\n',
        'say )\n',
        'say =\n',
        'if true\nsay "missing indentation"\n',
        'score = 1\nsay scroe\n',
        'x = 1\nx = "text"\n',
        'if 1\n    say 2\n',
        'make f x:Int -> Int\n    give x\nsay f 1 2\n',
        'make f x:Int -> Int\n    give x\nsay f "x"\n',
        'make f -> Int\n    give "x"\n',
        'break\n',
        'continue\n',
    ]:
        path.write_text(source)
        compare("check",path)
    path.write_text('page "/"\n    webui.heading "SE"\n')
    compare("web","check",path)
    print("Exact diagnostic and CLI comparisons passed.")
