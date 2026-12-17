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

expect_fail_code() {
  local nombre="$1"
  local codigo="$2"
  local contenido="$3"
  local salida
  printf '%s\n' "$contenido" > "$tmp/$nombre.pengu"
  if salida="$("$pengu" check "$tmp/$nombre.pengu" 2>&1)"; then
    echo "error: el contrato '$nombre' debía fallar al compilar" >&2
    exit 1
  fi
  if [[ "$salida" != *"$codigo"* ]]; then
    echo "error: el contrato '$nombre' debía fallar con $codigo" >&2
    printf '%s\n' "$salida" >&2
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

expect_fail_code "ventana_no_send" "E0609" 'invoke "../../src/raylib_ext"
main = -> void
  v = raylib_ext::Window(64, 64, "x")
  mut t = thread(() -> bool
    v.is_ready()
  )
  t.join()'

expect_fail_code "audio_no_send" "E0609" 'invoke "../../src/raylib_ext"
main = -> void
  a = raylib_ext::AudioDevice()
  mut t = thread(() -> bool
    a.is_ready()
  )
  t.join()'

expect_fail_code "handle_no_send" "E0609" 'invoke "../../src/raylib_ext"
main = -> void
  h = raylib_ext::load_image("x")
  mut t = thread(() -> bool
    h.is_valid()
  )
  t.join()'

expect_fail_code "guard_ref_no_captura" "E0607" 'invoke "../../src/raylib_ext"
invoke "../../native/raylib.d" as rl
usar = (m: ref<raylib_ext::FrameGuard>) -> void
  mut t = thread(() -> void
    m.clear_background(rl::BLACK)
  )
  t.join()
main = -> void
  pass'

expect_fail "camera_rig_no_send" 'invoke "../../native/raylib.d" as rl
invoke "../../src/rcamera_ext"
enviar = <T needs Send>(x: T) -> void
  pass
main = -> void
  camara = rcamera_ext::camera(rl::Vector3(float::from(0.0), float::from(0.0), float::from(1.0)), rl::Vector3(float::from(0.0), float::from(0.0), float::from(0.0)), rl::Vector3(float::from(0.0), float::from(1.0), float::from(0.0)), float::from(45.0), 0)
  enviar(camara)'

if grep -nE '^[[:space:]]*(mut[[:space:]]+)?[A-Za-z_][A-Za-z0-9_]*[[:space:]]*=[[:space:]]*\(.*(raw<|[^A-Za-z_]unsafe[^A-Za-z_])' src/raylib_ext.pengu src/raygui_ext.pengu src/rcamera_ext.pengu src/raymath_ext.pengu; then
  echo "error: una firma pública de los wrappers expone raw<T> o exige unsafe" >&2
  exit 1
fi

echo "contratos: ok"
