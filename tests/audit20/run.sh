#!/usr/bin/env bash
set -eu
export AUDIT21_ONLY="${AUDIT21_ONLY:-${AUDIT20_ONLY:-}}"
export AUDIT21_EXTRA_FLAGS="${AUDIT21_EXTRA_FLAGS:-${AUDIT20_EXTRA_FLAGS:-}}"
exec bash "$(dirname "$0")/../audit21/run.sh"
