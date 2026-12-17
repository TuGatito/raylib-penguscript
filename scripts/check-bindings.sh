#!/usr/bin/env bash
# Comprueba que los .d.pengu cubren todas las funciones públicas declaradas en
# las cabeceras vendorizadas y que el shim C declara todas sus funciones.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

python3 - "$root" <<'PY'
import pathlib
import re
import sys

root = pathlib.Path(sys.argv[1])


def strip_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def macro_functions(path: pathlib.Path, macro: str) -> set[str]:
    text = strip_comments(path.read_text(errors="ignore"))
    names: set[str] = set()
    for match in re.finditer(r"\b" + re.escape(macro) + r"\b([^;{}]*?);", text, flags=re.S):
        declaration = " ".join(match.group(1).split())
        name = re.search(r"([A-Za-z_][A-Za-z0-9_]*)\s*\(", declaration)
        if name:
            names.add(name.group(1))
    return names


def inline_rmapi_functions(path: pathlib.Path) -> set[str]:
    text = strip_comments(path.read_text(errors="ignore"))
    names: set[str] = set()
    for line in text.splitlines():
        if not re.match(r"^\s*RMAPI\b", line):
            continue
        before_call = line.split("(", 1)[0]
        name = re.search(r"([A-Za-z_][A-Za-z0-9_]*)\s*$", before_call)
        if name:
            names.add(name.group(1))
    return names


def binding_functions(path: pathlib.Path) -> set[str]:
    text = path.read_text(errors="ignore")
    return set(re.findall(r"^  ([A-Za-z_][A-Za-z0-9_]*) = \(", text, re.M))


modules = [
    ("raylib", root / "vendor/raylib/src/raylib.h", "RLAPI", root / "native/raylib.d.pengu"),
    ("raymath", root / "vendor/raylib/src/raymath.h", "RMAPI", root / "native/raymath.d.pengu"),
    ("rcamera", root / "vendor/raylib/src/rcamera.h", "RLAPI", root / "native/rcamera.d.pengu"),
    ("rlgl", root / "vendor/raylib/src/rlgl.h", "RLAPI", root / "native/rlgl.d.pengu"),
    ("raygui", root / "vendor/raygui/raygui.h", "RAYGUIAPI", root / "native/raygui.d.pengu"),
]

failed = False
for name, header, macro, binding in modules:
    if name == "raymath":
        expected = inline_rmapi_functions(header)
    else:
        expected = macro_functions(header, macro)
    actual = binding_functions(binding)
    missing = sorted(expected - actual)
    extra = sorted(actual - expected)
    print(f"{name}: {len(actual)} funciones en el binding, {len(expected)} en la cabecera")
    if missing:
        failed = True
        print(f"  faltan: {', '.join(missing)}", file=sys.stderr)
    if extra:
        failed = True
        print(f"  sobran: {', '.join(extra)}", file=sys.stderr)

c_path = root / "native/src/raylib_pengu_extra.c"
c_text = strip_comments(c_path.read_text())
c_functions = set()
for match in re.finditer(r"(?m)^(?!static\b)[A-Za-z_][A-Za-z0-9_ *]*\b(rp_[A-Za-z0-9_]+)\s*\([^;]*\)\s*\{", c_text):
    c_functions.add(match.group(1))
shim_actual = binding_functions(root / "native/raylib_pengu_extra.d.pengu")
shim_missing = sorted(c_functions - shim_actual)
shim_extra = sorted(shim_actual - c_functions)
print(f"shim C: {len(c_functions)} funciones, {len(shim_actual)} declaradas")
if shim_missing:
    failed = True
    print(f"  funciones C sin declarar: {', '.join(shim_missing)}", file=sys.stderr)
if shim_extra:
    failed = True
    print(f"  declaraciones sin función C: {', '.join(shim_extra)}", file=sys.stderr)

if failed:
    sys.exit(1)
PY
