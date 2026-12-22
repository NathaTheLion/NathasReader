#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
sd="${1:-/media/$USER/F03F-0EDC}"
mountpoint -q "$sd" || { echo 'Monta la microSD'; exit 1; }
sha256sum -c NathasReader.cia.sha256
python3 check_cia.py
if find "$sd/Nintendo 3DS" -ipath '*/title/00040000/0f7b1900' -type d -print -quit | grep -q .; then
 echo "Ya hay un título con este ID. Comprueba su nombre en FBI antes de instalar."; exit 1
fi
mkdir -p "$sd/cias"
cp NathasReader.cia "$sd/cias/NathasReader.cia.part"
cmp NathasReader.cia "$sd/cias/NathasReader.cia.part"
mv "$sd/cias/NathasReader.cia.part" "$sd/cias/NathasReader.cia"
sync
echo 'En FBI abre SD > cias > NathasReader.cia > Install CIA'
