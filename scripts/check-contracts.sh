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

expect_fail "handle_privado" 'invoke "../../src/penguray"
main = -> void
  t = penguray::TextureHandle()'

expect_fail "frame_privado" 'invoke "../../src/penguray"
main = -> void
  m = penguray::FrameGuard()'

expect_fail "raw_eliminado" 'invoke "../../src/penguray"
invoke "../../native/raylib.d" as rl
main = -> void
  v = penguray::Window(64, 64, "x")
  f = penguray::default_font(v)
  x = f.raw()'

expect_fail "textinput_privado" 'invoke "../../src/pengugui"
main = -> void
  t = pengugui::TextInput("x", 8)'

expect_fail "modo_textura_manual" 'invoke "../../src/penguray"
invoke "../../native/raylib.d" as rl
main = -> void
  v = penguray::Window(64, 64, "x")
  r = penguray::render_texture(v, 8, 8)
  r.begin()'

expect_fail_code "ventana_no_send" "E0609" 'invoke "../../src/penguray"
main = -> void
  v = penguray::Window(64, 64, "x")
  mut t = thread(() -> bool
    v.is_ready()
  )
  t.join()'

expect_fail_code "audio_no_send" "E0609" 'invoke "../../src/penguray"
main = -> void
  a = penguray::AudioDevice()
  mut t = thread(() -> bool
    a.is_ready()
  )
  t.join()'

expect_fail_code "handle_no_send" "E0609" 'invoke "../../src/penguray"
main = -> void
  h = penguray::load_image("x")
  mut t = thread(() -> bool
    h.is_valid()
  )
  t.join()'

expect_fail_code "material_no_send" "E0609" 'invoke "../../src/penguray"
main = -> void
  v = penguray::Window(64, 64, "x")
  m = penguray::material_default(v)
  mut t = thread(() -> bool
    m.is_valid()
  )
  t.join()'

expect_fail_code "mesh_no_send" "E0609" 'invoke "../../src/penguray"
main = -> void
  v = penguray::Window(64, 64, "x")
  m = penguray::gen_mesh_cube(v, float::from(1.0), float::from(1.0), float::from(1.0))
  mut t = thread(() -> bool
    m.is_valid()
  )
  t.join()'

expect_fail_code "model_no_send" "E0609" 'invoke "../../src/penguray"
main = -> void
  v = penguray::Window(64, 64, "x")
  m = penguray::model_from_cube(v, float::from(1.0), float::from(1.0), float::from(1.0))
  mut t = thread(() -> bool
    m.is_valid()
  )
  t.join()'

expect_fail_code "guard_ref_no_captura" "E0607" 'invoke "../../src/penguray"
invoke "../../native/raylib.d" as rl
usar = (m: ref<penguray::FrameGuard>) -> void
  mut t = thread(() -> void
    m.clear_background(rl::BLACK)
  )
  t.join()
main = -> void
  pass'

expect_fail "camera_rig_no_send" 'invoke "../../native/raylib.d" as rl
invoke "../../src/pengucam"
enviar = <T needs Send>(x: T) -> void
  pass
main = -> void
  camara = pengucam::camera(rl::Vector3(float::from(0.0), float::from(0.0), float::from(1.0)), rl::Vector3(float::from(0.0), float::from(0.0), float::from(0.0)), rl::Vector3(float::from(0.0), float::from(1.0), float::from(0.0)), float::from(45.0), 0)
  enviar(camara)'

if grep -nE '^[[:space:]]*(mut[[:space:]]+)?[A-Za-z_][A-Za-z0-9_]*[[:space:]]*=[[:space:]]*\(.*(raw<|[^A-Za-z_]unsafe[^A-Za-z_])' src/penguray.pengu src/pengugui.pengu src/pengucam.pengu src/pengumath.pengu; then
  echo "error: una firma pública de los wrappers expone raw<T> o exige unsafe" >&2
  exit 1
fi

echo "contratos: ok"
