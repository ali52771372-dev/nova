#!/usr/bin/env python3
"""Checks backends of the example apps without a screen (works on Termux).

For every app with a Python backend it starts backend/main.py, sends one JSON
request per method it knows, and prints the answer. It also checks that the
backend exits cleanly when its input closes.

    python3 termux/backend_check.py [examples-dir]
"""
import json
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SDK = HERE.parent
EXAMPLES = Path(sys.argv[1]) if len(sys.argv) > 1 else SDK / "examples"

# method name -> arguments to send; add a line when an example gains a method
KNOWN = {
    "cpu-temp": [("cpu_temp", [])],
}


def run_app(app):
    main = app / "backend" / "main.py"
    if not main.is_file():
        return None
    env = dict(os.environ, PYTHONPATH=f"{SDK / 'python'}:{app / 'backend' / 'lib'}",
               CASPIAN_APP_DIR=str(app), CASPIAN_APP_DATA=str(app / ".data"))
    proc = subprocess.Popen([sys.executable, "-u", "-B", str(main)], cwd=str(app), env=env,
                            stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    results = []
    for i, (method, args) in enumerate(KNOWN.get(app.name, []), start=1):
        proc.stdin.write(json.dumps({"id": i, "method": method, "args": args}) + "\n")
        proc.stdin.flush()
        line = proc.stdout.readline()
        results.append((method, line.strip() or "no answer"))
        # a sensor file that this device does not have is a skip, not a failure
        if '"error"' in results[-1][1] and "/sys/" in results[-1][1] and "No such file" in results[-1][1]:
            results[-1] = (method, "skipped: this device has no such sensor")
    proc.stdin.close()
    try:
        code = proc.wait(timeout=5)
    except subprocess.TimeoutExpired:
        proc.kill()
        code = "did not stop"
    return results, code


def main():
    failed = 0
    for app in sorted(p for p in EXAMPLES.iterdir() if p.is_dir()):
        out = run_app(app)
        if out is None:
            continue
        results, code = out
        ok = code == 0 and all('"error": null' in r or '"error":null' in r or "skipped" in r
                               for _, r in results)
        failed += 0 if ok else 1
        print(("OK  " if ok else "FAIL"), app.name, "exit=%s" % code)
        for method, answer in results:
            print("     %s -> %s" % (method, answer))
    print("done, failures: %d" % failed)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
