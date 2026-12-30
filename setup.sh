#!/bin/sh
set -e

cmake -B build
cmake --build build --parallel 4

echo
echo "=== self-check: cases, and arcana on its own sources ==="
ctest --test-dir build --output-on-failure --parallel 4
