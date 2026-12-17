#!/usr/bin/env bash
# Verifica que los guards de contexto fallan con un pánico controlado y que
# la ventana se cierra limpiamente. Requiere DISPLAY (abre una ventana real).
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$root"
pengu="${PENGU:-pengu}"
timeout_s="${TEST_TIMEOUT:-60}"

command -v "$pengu" >/dev/null 2>&1 || { echo "error: no se encontró '$pengu' en PATH" >&2; exit 1; }
[[ -n "${DISPLAY:-}" ]] || { echo "error: DISPLAY no está definido" >&2; exit 1; }

con_timeout() {
  local segundos="$1"
  shift
  if command -v timeout >/dev/null 2>&1; then
    timeout "$segundos" "$@"
  else
    "$@"
  fi
}

expect_panic() {
  local escenario="$1"
  local mensaje="$2"
  local salida
  if salida="$(PENGU_GUARD_TEST="$escenario" con_timeout "$timeout_s" "$pengu" run tests/guard_failures.pengu 2>&1)"; then
    echo "error: el escenario '$escenario' debía terminar con pánico" >&2
    exit 1
  fi
  if [[ "$salida" != *"panic: $mensaje"* ]]; then
    echo "error: el escenario '$escenario' no produjo el pánico esperado: $mensaje" >&2
    printf '%s\n' "$salida" >&2
    exit 1
  fi
  if [[ "$salida" != *"Window closed successfully"* ]]; then
    echo "error: el escenario '$escenario' no cerró la ventana limpiamente" >&2
    printf '%s\n' "$salida" >&2
    exit 1
  fi
}

expect_panic "nested_frame" "no se puede abrir un frame"
expect_panic "nested_texture" "RenderTextureHandle.with necesita un frame activo"
expect_panic "nested_camera" "CameraRig.with necesita un frame activo"
expect_panic "nested_shader" "with_shader necesita un frame activo"
expect_panic "nested_font" "with_font necesita un frame activo"
expect_panic "style_with_font" "pengugui::load_style_default no puede cambiar el estilo con with_font activo"
expect_panic "invalid_image_duplicate" "ImageHandle.duplicate necesita una imagen válida"
expect_panic "invalid_font_from_image" "font_from_image necesita una imagen válida"
expect_panic "invalid_image_from_texture" "image_from_texture necesita una textura válida"
expect_panic "invalid_image_resize" "ImageHandle.resize necesita una imagen válida"
expect_panic "nested_mode2d" "with_mode2d necesita un frame activo y no se puede anidar"
expect_panic "nested_blend" "with_blend necesita un frame activo y no se puede anidar"
expect_panic "nested_scissor" "with_scissor necesita un frame activo y no se puede anidar"
expect_panic "incompatible_animation" "ModelAnimationSetHandle.update: animación incompatible con el modelo"

echo "contratos de runtime: ok"
