#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_WASM="${ROOT_DIR}/web/dist/vogelleiche_demos.wasm"

mkdir -p "$(dirname "${OUT_WASM}")"

cd "${ROOT_DIR}"
blood build web_demos --release --target wasm32-unknown-unknown --emit cdylib -o "${OUT_WASM}"

BYTES="$(wc -c < "${OUT_WASM}" | tr -d ' ')"
KB="$(awk "BEGIN { printf \"%.1f\", ${BYTES} / 1024 }")"
echo "Built ${OUT_WASM}: ${BYTES} bytes (${KB} KB)"
