#!/usr/bin/env bash
# Ejecuta el benchmark headless reproducible de penguray.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$root"
pengu="${PENGU:-pengu}"
"$pengu" run tests/benchmark.pengu
