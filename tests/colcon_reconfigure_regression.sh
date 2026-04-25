#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
RSCF_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
WORKSPACE_ROOT="$(cd "$RSCF_ROOT/.." && pwd)"
TMP_DIR="$(mktemp -d)"

cleanup() {
  rm -rf "$TMP_DIR"
}
trap cleanup EXIT

run_build() {
  local label="$1"
  echo "=== ${label} ==="
  colcon build \
    --base-paths "$WORKSPACE_ROOT" \
    --build-base "$TMP_DIR/build" \
    --install-base "$TMP_DIR/install" \
    --test-result-base "$TMP_DIR/test_results" \
    --packages-select RSCF_A
}

run_build "first configure+build"
run_build "second configure+build"
