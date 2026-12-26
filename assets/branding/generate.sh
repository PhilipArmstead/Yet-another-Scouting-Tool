#!/usr/bin/env bash
# SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Regenerates yast.ico and the PNGs in it from the master SVG.
#
# Requires: rsvg-convert (librsvg), python3.

set -euo pipefail

cd "$(dirname "$0")"

MASTER="yast.svg"
SIZES=(16 24 32 48 64 128 256)

command -v rsvg-convert >/dev/null || { echo "rsvg-convert not found" >&2; exit 1; }

rm -rf png
mkdir -p png

for size in "${SIZES[@]}"; do
	rsvg-convert -w "${size}" -h "${size}" "${MASTER}" -o "png/${size}.png"
done

# Every entry stored as PNG, which the shell has decoded since Vista.
python3 make-ico.py yast.ico png/16.png png/24.png png/32.png png/48.png png/64.png png/128.png png/256.png

echo "Icons regenerated."
