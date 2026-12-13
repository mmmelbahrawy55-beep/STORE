#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p bin
force=0
if [ "${1:-}" = "--rebuild" ]; then force=1; shift; fi
if [ "$#" -eq 0 ]; then set -- --open; fi
if [ "$force" = 0 ] && [ -x bin/stockflow ]; then
    if ./bin/stockflow --version 2>/dev/null | grep -Fqx 'StockFlow 2.2'; then
        exec ./bin/stockflow "$@"
    fi
fi
if [ "$force" = 0 ] && [ "$(uname -s)" = Linux ] && [ "$(uname -m)" = x86_64 ] && [ -f bin/stockflow-linux-x64 ]; then
    chmod +x bin/stockflow-linux-x64
    exec ./bin/stockflow-linux-x64 "$@"
fi
CXX_CMD=${CXX:-c++}
if ! command -v "$CXX_CMD" >/dev/null 2>&1; then
    echo "StockFlow requires a C++ compiler (g++ or clang++)."
    exit 1
fi
"$CXX_CMD" -std=c++11 -O2 -Wall -Wextra -pedantic -Iinclude src/*.cpp -o bin/stockflow
exec ./bin/stockflow "$@"
