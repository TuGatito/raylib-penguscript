#!/usr/bin/env bash
# Comprueba contratos de la API segura que deben fallar en compilación:
# constructores privados de handles, ausencia de escape raw y clases no
# construibles fuera de las fábricas.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$root"
pengu="${PENGU:-pengu}"

command -v "$pengu" >/dev/null 2>&1 || { echo "error: no se encontró '$pengu' en PATH" >&2; exit 1; }

tmp="$(mktemp -d "$root/tests/.contracts-XXXXXX")"
trap 'rm -rf "$tmp"' EXIT

expect_fail() {
  local nombre="$1"
  local contenido="$2"
  printf '%s\n' "$contenido" > "$tmp/$nombre.pengu"
  if "$pengu" check "$tmp/$nombre.pengu" >/dev/null 2>&1; then
    echo "error: el contrato '$nombre' debía fallar al compilar" >&2
    exit 1
  fi
}

expect_fail "handle_privado" 'invoke "../../src/raylib_ext"
main = -> void
  t = raylib_ext::TextureHandle()'

expect_fail "frame_privado" 'invoke "../../src/raylib_ext"
main = -> void
  m = raylib_ext::FrameGuard()'

expect_fail "raw_eliminado" 'invoke "../../src/raylib_ext"
invoke "../../native/raylib.d" as rl
main = -> void
  v = raylib_ext::Window(64, 64, "x")
  f = raylib_ext::default_font(v)
  x = f.raw()'

expect_fail "textinput_privado" 'invoke "../../src/raygui_ext"
main = -> void
  t = raygui_ext::TextInput("x", 8)'

expect_fail "modo_textura_manual" 'invoke "../../src/raylib_ext"
invoke "../../native/raylib.d" as rl
main = -> void
  v = raylib_ext::Window(64, 64, "x")
  r = raylib_ext::render_texture(v, 8, 8)
  r.begin()'

echo "contratos: ok"
