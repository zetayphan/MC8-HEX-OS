#!/data/data/com.termux/files/usr/bin/sh
set -eu
cd "$(dirname "$0")"
if ! command -v python3 >/dev/null 2>&1; then
    echo 'Install Python with pkg install python and try again.' >&2
    exit 1
fi
exec python3 -B companion.py "$@"
