#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITARM="${DEVKITARM:-$DEVKITPRO/devkitARM}"
export PATH="$DEVKITPRO/tools/bin:$DEVKITARM/bin:$PWD/.home-tools:$PATH"
test -f "$DEVKITARM/3ds_rules" || { echo "Falta devkitARM"; exit 1; }
python3 tools_home.py
bash build-anime.sh
make -j"${JOBS:-4}" cia 2>&1 | tee build-home.log
python3 check_cia.py
sha256sum LionDen.cia >LionDen.cia.sha256
echo "Listo $PWD/LionDen.cia"
