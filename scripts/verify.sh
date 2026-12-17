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

mapfile -t fuentes < <(find src examples tests -name '*.pengu' -type f | sort)

info "Formato"
"$pengu" fmt --check "${fuentes[@]}"

info "Diagnósticos"
"$pengu" check "${fuentes[@]}"

info "Bindings y auditoría"
"$pengu" audit
"$pengu" bindgen --check vendor/raylib/src/raylib.h --realm raylib --out native/raylib.d.pengu
"$pengu" bindgen --check vendor/raylib/src/raymath.h -I vendor/raylib/src \
  --base vendor/raylib/src/raylib.h --base-realm raylib --base-module native/raylib.d \
  --realm raymath --out native/raymath.d.pengu
"$pengu" bindgen --check vendor/raylib/src/rcamera.h -I vendor/raylib/src \
  --include vendor/raylib/src/raylib.h --base vendor/raylib/src/raylib.h \
  --base-realm raylib --base-module native/raylib.d --realm rcamera \
  --out native/rcamera.d.pengu
"$pengu" bindgen --check vendor/raylib/src/rlgl.h -I vendor/raylib/src \
  --base vendor/raylib/src/raylib.h --base-realm raylib --base-module native/raylib.d \
  --realm rlgl --out native/rlgl.d.pengu
"$pengu" bindgen --check vendor/raygui/raygui.h -I vendor/raylib/src \
  --include vendor/raylib/src/raylib.h --base vendor/raylib/src/raylib.h \
  --base-realm raylib --base-module native/raylib.d --realm raygui \
  --out native/raygui.d.pengu
scripts/check-bindings.sh

info "Contratos de compilación"
PENGU="$pengu" scripts/check-contracts.sh

info "Prueba headless"
con_timeout "$test_timeout" "$pengu" run tests/headless.pengu
con_timeout "$test_timeout" "$pengu" run tests/invalid_handles.pengu
con_timeout "$test_timeout" "$pengu" run tests/callbacks.pengu
con_timeout "$test_timeout" "$pengu" run tests/audio_runtime.pengu
con_timeout "$test_timeout" "$pengu" run tests/stress.pengu

if [[ "${PENGU_SKIP_GRAPHICS:-0}" == "1" ]]; then
  info "Prueba gráfica omitida (PENGU_SKIP_GRAPHICS=1)"
elif [[ -z "${DISPLAY:-}" ]]; then
  info "Prueba gráfica omitida (sin DISPLAY)"
else
  info "Prueba gráfica"
  con_timeout "$graphics_timeout" "$pengu" run tests/graphics.pengu
  info "Estrés gráfico"
  con_timeout "$graphics_timeout" "$pengu" run tests/stress_graphics.pengu
  info "Animación skeletal runtime"
  con_timeout "$graphics_timeout" "$pengu" run tests/animation_runtime.pengu
  info "Contratos de runtime de guards"
  PENGU="$pengu" TEST_TIMEOUT="$test_timeout" scripts/check-runtime-contracts.sh
fi

info "Todo correcto"
