#!/usr/bin/env bash
# Ejecuta el benchmark gráfico 3D (requiere DISPLAY o xvfb-run).
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$root"
pengu="${PENGU:-pengu}"
"$pengu" run tests/benchmark_graphics.pengu
