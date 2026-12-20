#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
g++ -std=c++11 -O1 -ffunction-sections -fdata-sections -Wl,--gc-sections -Itests/audit12 -Iinclude tests/audit13/ahead.cpp -pthread ${CXXFLAGS:-} -o "$d/t"
timeout 20 "$d/t"
