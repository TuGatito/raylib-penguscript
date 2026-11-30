#!/usr/bin/env bash
# Verifica formato, diagnósticos y pruebas de raylib-penguscript.
#
# Uso:
#   scripts/verify.sh
#   PENGU_SKIP_GRAPHICS=1 scripts/verify.sh   # solo pruebas sin ventana
#   PENGU=/ruta/a/pengu scripts/verify.sh
#
# Variables:
#   PENGU                 binario de PenguScript (por defecto: pengu)
#   PENGU_SKIP_GRAPHICS   1 para omitir tests/graphics.pengu
#   TEST_TIMEOUT          segundos para headless (por defecto: 60)
#   GRAPHICS_TIMEOUT      segundos para graphics (por defecto: 120)

set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$root"

pengu="${PENGU:-pengu}"
test_timeout="${TEST_TIMEOUT:-60}"
graphics_timeout="${GRAPHICS_TIMEOUT:-120}"

info() { printf '\n== %s ==\n' "$*"; }
fail() { printf 'error: %s\n' "$*" >&2; exit 1; }

con_timeout() {
  local segundos="$1"
  shift
  if command -v timeout >/dev/null 2>&1; then
    timeout "$segundos" "$@"
  else
    "$@"
  fi
}

command -v "$pengu" >/dev/null 2>&1 || fail "no se encontró '$pengu' en PATH"

[[ -f native/lib/libraylib.a ]] || fail "falta native/lib/libraylib.a; ejecuta scripts/setup-linux.sh"
[[ -f native/lib/libraygui.a ]] || fail "falta native/lib/libraygui.a; ejecuta scripts/setup-linux.sh"

mapfile -t fuentes < <(find src examples tests -name '*.pengu' -type f | sort)

info "Formato"
"$pengu" fmt --check "${fuentes[@]}"

info "Diagnósticos"
"$pengu" check "${fuentes[@]}"

info "Prueba headless"
con_timeout "$test_timeout" "$pengu" run tests/headless.pengu

if [[ "${PENGU_SKIP_GRAPHICS:-0}" == "1" ]]; then
  info "Prueba gráfica omitida (PENGU_SKIP_GRAPHICS=1)"
elif [[ -z "${DISPLAY:-}" ]]; then
  info "Prueba gráfica omitida (sin DISPLAY)"
else
  info "Prueba gráfica"
  con_timeout "$graphics_timeout" "$pengu" run tests/graphics.pengu
fi

info "Todo correcto"
