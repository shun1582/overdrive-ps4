#!/bin/sh
set -eu
cd "$(dirname "$0")"
envdir="$HOME/Library/Application Support/Overdrive Companion/venv"
if [ ! -x "$envdir/bin/python3" ]; then python3 -m venv "$envdir"; fi
"$envdir/bin/python3" -c 'import nacl.bindings' 2>/dev/null || "$envdir/bin/python3" -m pip install PyNaCl==1.6.2
exec "$envdir/bin/python3" companion.py
