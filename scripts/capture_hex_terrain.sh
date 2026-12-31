#!/bin/sh
# Xvfb supplies a display only; the canonical runner captures engine readback.
set -eu
script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(CDPATH= cd -- "$script_dir/.." && pwd)
output=${1:-"$repo_dir/examples/hex-terrain/hex-terrain-vulkan-latest.png"}
export ALSOFT_DRIVERS=${ALSOFT_DRIVERS:-null}
export VK_ICD_FILENAMES=${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}
exec xvfb-run -a python3 "$script_dir/capture_example.py" \
    --example hex-terrain --out "$output" --frames "${CAPTURE_FRAMES:-120}"
