#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
g++ -std=c++11 -O1 -g -ffunction-sections -fdata-sections -Wl,--gc-sections \
  -Itests/audit09 -Iinclude -Ithird_party/minizip/include -Ithird_party/stb \
  ${CXXFLAGS:-} tests/audit09/test.cpp -lcurl -o "$d/test"
(cd "$d" && ./test)
