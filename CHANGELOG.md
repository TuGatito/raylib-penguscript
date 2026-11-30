# Changelog

Todos los cambios relevantes de este proyecto se documentan aquí. El formato
sigue [Keep a Changelog](https://keepachangelog.com/es/1.0.0/) y el proyecto
usa [versionado semántico](https://semver.org/lang/es/).

## No publicado

### Añadido

- Fase 0 de la capa extendida `raylib_ext`: prueba de concepto de recursos con
  ciclo de vida automático. `Window`, `TextureHandle` y `FontHandle` guardan su
  estado tras `shared`; las copias comparten el recurso y el último wrapper vivo
  lo libera.
- `TextureHandle.raw()`/`FontHandle.raw()` como escape hatch a la API cruda, y
  `default_font()` para la fuente por defecto, que no se descarga.
- `examples/phase0.pengu`: comprueba copia de textura, copia de ventana, fuente
  por defecto intacta tras morir el wrapper y orden de destrucción.

### Notas

- Los nombres `TextureHandle` y `FontHandle` son provisionales. El compilador
  actual reduce los tipos cualificados a su nombre simple, así que un wrapper
  local llamado `Texture` o `Font` taparía al tipo crudo homónimo.
- La capa es aditiva: `native/*.d.pengu` y los ejemplos existentes no cambian.

## 0.1.0

Primera versión de los enlaces crudos de raylib para PenguScript. Todavía no
hay envoltorio idiomático: se expone la API de C tal cual.

### Añadido

- Enlaces generados con `pengu bindgen` para raylib `6.5-dev` (commit
  `881c79bf`): `raylib` (620 funciones), `raymath` (146), `rcamera` (12),
  `rlgl` (163) y `raygui` (61), con sus enums, records, alias, callbacks y
  constantes.
- `pengu.toml` con las bibliotecas estáticas `libraylib.a` y `libraygui.a` y
  los enlaces de OpenGL/X11.
- `src/lib.pengu` para invocar los cinco reinos desde otro módulo.
- `examples/smoke.pengu` (versión, color, raymath, rlgl y rcamera sin ventana)
  y `examples/window.pengu` (ventana real con texto y controles de raygui).
- `scripts/setup-linux.sh`: construye las bibliotecas si faltan y crea en
  `native/lib/linker` los enlaces `lib*.so` a partir de los `.so.N` del
  sistema, para enlazar sin paquetes `-devel`.
- `native/src/raygui_impl.c` con `RAYGUI_IMPLEMENTATION` para producir
  `libraygui.a`.
- Documentación de las órdenes de regeneración de los cinco módulos, incluido
  `--include raylib.h` para `rcamera.h` y `raygui.h`.

### Verificado

- Los cinco archivos comprometidos se reproducen byte a byte con el bindgen
  actual.
- `pengu check` y `pengu run examples/smoke.pengu` funcionan; la ventana de
  `examples/window.pengu` renderiza raylib y raygui y se cierra limpiamente.
