#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
g++ -std=c++11 -Itests/audit03 -Iinclude -Ithird_party/stb tests/audit14/reopen.cpp tests/audit03/stb.cpp -lcurl ${CXXFLAGS:-} -o "$d/t"
"$d/t"
