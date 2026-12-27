"""Backend side of a Caspian app: one JSON object per line on stdin/stdout.

    from caspian import backend

    @backend.method
    def add(a, b):
        return a + b

    backend.run()
"""
import json
import os
import sys
import threading
import traceback

data_dir = os.environ.get("CASPIAN_APP_DATA", ".")
_methods = {}
_lock = threading.Lock()
_out = sys.stdout


def method(fn):
    """Make a function callable from QML: Backend.call("name", [args], callback)."""
    _methods[fn.__name__] = fn
    return fn


def _send(obj):
    line = json.dumps(obj, ensure_ascii=False)
    with _lock:
        _out.write(line + "\n")
        _out.flush()


def emit(name, data=None):
    """Send an event to the app (Backend.onEvent)."""
    _send({"event": name, "data": data})


def run():
    # keep print() from corrupting the protocol
    sys.stdout = sys.stderr
    for line in sys.stdin:
        ident = None
        try:
            msg = json.loads(line)
            ident = msg.get("id")
            args = msg.get("args")
            if args is None:
                args = []
            elif not isinstance(args, list):
                args = [args]
            fn = _methods.get(msg.get("method"))
            if fn is None:
                raise LookupError("no such method: %s" % msg.get("method"))
            _send({"id": ident, "result": fn(*args)})
        except Exception as error:  # one bad call must not end the backend
            traceback.print_exc()
            _send({"id": ident, "error": "%s: %s" % (type(error).__name__, error)})
