#!/usr/bin/env bash
# The AUDIT20 regression suite includes the 18 AUDIT19 scenarios and new log names.
set -eu
export AUDIT20_ONLY="${AUDIT20_ONLY:-${AUDIT19_ONLY:-}}"
export AUDIT20_EXTRA_FLAGS="${AUDIT20_EXTRA_FLAGS:-${AUDIT19_EXTRA_FLAGS:-}}"
exec bash "$(dirname "$0")/../audit20/run.sh"
