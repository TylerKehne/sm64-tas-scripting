#!/bin/sh
# The database viewer (analysis/db_viewer.py) with no argument needed: from a terminal, or
# by a double click where the file manager runs scripts. It runs in scripts/.sc_db-venv once
# that is made; before that, python3 starts it and makes the environment (Python 3.11 or
# later).
here=$(cd "$(dirname "$0")" && pwd)
python="$here/../scripts/.sc_db-venv/bin/python"
[ -x "$python" ] || python=python3
exec "$python" "$here/db_viewer.py" "$@"
