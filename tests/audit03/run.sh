#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
${CXX:-g++} -std=c++11 -Itests/audit03 -Iinclude -Ithird_party/stb tests/audit03/test.cpp tests/audit03/stb.cpp source/shared/manga_online.cpp -lcurl -o "$work/test"
"$work/test"
echo 'PASS: AUDIT03 virtual index, HTTPS guard, parser and bounds (host simulation)'
