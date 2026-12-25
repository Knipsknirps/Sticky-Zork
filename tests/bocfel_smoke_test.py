#!/usr/bin/env python3
"""Exercise the same generic Bocfel entry point as the serial firmware."""

import os
import subprocess
import sys
import tempfile
from pathlib import Path

binary = sys.argv[1]
version = subprocess.run([binary, "-v"], capture_output=True, text=True, timeout=10)
assert version.returncode == 0, version.stderr
assert "Bocfel" in version.stdout, version.stdout

missing = subprocess.run(
    [binary, "-C", "/nonexistent/sticky-zork-missing.z3"],
    capture_output=True, text=True, timeout=10,
)
assert missing.returncode != 0, missing.stdout

story = os.environ.get("STICKY_ZORK_TEST_STORY")
if story:
    with tempfile.TemporaryDirectory(prefix="sticky-zork-test-") as directory:
        save = Path(directory) / "zork1.sav"
        commands = f"open mailbox\nsave\n{save}\nrestore\n{save}\nquit\ny\n"
        game = subprocess.run(
            [binary, "-C", story], input=commands,
            capture_output=True, text=True, timeout=30,
        )
        assert game.returncode == 0, game.stderr
        assert "mailbox" in game.stdout.lower(), game.stdout
        assert "leaflet" in game.stdout.lower(), game.stdout
        assert game.stdout.count("Ok.") >= 2, game.stdout
        data = save.read_bytes()
        assert data[:4] == b"FORM" and data[8:12] == b"IFZS"
