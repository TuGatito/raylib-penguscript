#!/usr/bin/env bash
# Prepara las bibliotecas nativas que necesita raylib-penguscript en Linux.
#
# 1. Comprueba (y si hace falta construye) libraylib.a y libraygui.a.
# 2. Crea en native/lib/linker los enlaces `lib*.so` que usa el enlazador.
#
# En distribuciones sin los paquetes -devel solo existen los `.so.N` de
# runtime; `-lGL` busca `libGL.so` y falla. Los enlaces hacen que el enlace
# funcione sin instalar paquetes de desarrollo.
#
# Uso:
#   scripts/setup-linux.sh
#   RAYLIB_SRC=/ruta/raylib/src scripts/setup-linux.sh
#   RAYGUI_INCLUDE=/ruta/con/raygui.h scripts/setup-linux.sh

set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$root"

info() { printf '  %s\n' "$*"; }
fail() { printf 'error: %s\n' "$*" >&2; exit 1; }

find_raylib_src() {
  local candidate
  for candidate in \
    "${RAYLIB_SRC:-}" \
    "$root/../raylib/src" \
    "$root/../../raylib/src" \
    "$root/../raylib" \
    "$root/../../raylib"; do
    if [[ -n "$candidate" && -f "$candidate/Makefile" && -f "$candidate/raylib.h" ]]; then
      printf '%s\n' "$candidate"
      return 0
    fi
  done
  return 1
}

find_raygui_header() {
  local candidate
  for candidate in \
    "${RAYGUI_INCLUDE:-}" \
    "$(find_raylib_src 2>/dev/null || true)" \
    "$root/native/include"; do
    if [[ -n "$candidate" && -f "$candidate/raygui.h" ]]; then
      printf '%s\n' "$candidate"
      return 0
    fi
  done
  return 1
}

mkdir -p native/lib native/lib/linker

echo "Bibliotecas estáticas"
if [[ ! -f native/lib/libraylib.a ]]; then
  raylib_src="$(find_raylib_src || true)"
  if [[ -z "$raylib_src" ]]; then
    fail "falta native/lib/libraylib.a y no se encontró el clon de raylib. Define RAYLIB_SRC=/ruta/raylib/src o ejecuta: make -C /ruta/raylib/src PLATFORM=PLATFORM_DESKTOP && cp /ruta/raylib/src/libraylib.a native/lib/"
  fi
  info "construyendo raylib en $raylib_src"
  make -C "$raylib_src" PLATFORM=PLATFORM_DESKTOP
  cp "$raylib_src/libraylib.a" native/lib/libraylib.a
fi
info "native/lib/libraylib.a"

if [[ ! -f native/lib/libraygui.a ]]; then
  raygui_include="$(find_raygui_header || true)"
  if [[ -z "$raygui_include" ]]; then
    fail "falta native/lib/libraygui.a y no se encontró raygui.h. Copia raygui.h junto a raylib o define RAYGUI_INCLUDE=/ruta/con/raygui.h"
  fi
  info "compilando raygui desde $raygui_include/raygui.h"
  object="$(mktemp -t raygui-XXXXXX.o)"
  trap 'rm -f "$object"' EXIT
  cc -O2 -c -DRAYGUI_IMPLEMENTATION -I "$raygui_include" native/src/raygui_impl.c -o "$object"
  ar rcs native/lib/libraygui.a "$object"
  rm -f "$object"
  trap - EXIT
fi
info "native/lib/libraygui.a"

echo "Enlaces del sistema (solo si faltan los paquetes -devel)"
find_runtime() {
  local name="$1"
  if command -v ldconfig >/dev/null 2>&1; then
    # El runtime puede ser libGL.so.1 aunque no exista libGL.so (paquete -devel).
    ldconfig -p 2>/dev/null | awk -v n="lib$name.so" '$1 == n || index($1, n ".") == 1 { print $NF; exit }'
    return 0
  fi
  for dir in /lib64 /usr/lib64 /lib /usr/lib; do
    if [[ -e "$dir/lib$name.so" ]]; then
      printf '%s\n' "$dir/lib$name.so"
      return 0
    fi
    local found
    found="$(find "$dir" -maxdepth 2 -name "lib$name.so.*" 2>/dev/null | head -n 1 || true)"
    if [[ -n "$found" ]]; then
      printf '%s\n' "$found"
      return 0
    fi
  done
  return 0
}

missing=()
for lib in GL X11 Xrandr Xinerama Xcursor Xi; do
  target="$(find_runtime "$lib")"
  if [[ -z "$target" ]]; then
    missing+=("lib$lib.so")
    continue
  fi
  ln -sfn "$target" "native/lib/linker/lib$lib.so"
  info "lib$lib.so -> $target"
done

if (( ${#missing[@]} > 0 )); then
  fail "no se encontraron las bibliotecas de runtime: ${missing[*]}. Instala los paquetes de X11/OpenGL."
fi

echo
echo "Listo. Prueba con:"
echo "  pengu run examples/smoke.pengu"
echo "  pengu run examples/window.pengu"
