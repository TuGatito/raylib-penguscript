# Verificación

Esta página reúne los comandos para comprobar que los bindings y las capas
extendidas siguen funcionando.

## Preparación

No hay preparación de bibliotecas: las fuentes de raylib y raygui están en
`vendor/` y se compilan desde `pengu.toml`. Solo necesitas un compilador de
C++20, las cabeceras de desarrollo de OpenGL/X11 y `pengu` (0.4.0 o posterior).
Si trabajas en el compilador:

~~~bash
cd /ruta/a/PenguScript
./scripts/install.sh
~~~

## Script principal

~~~bash
scripts/verify.sh
~~~

Ejecuta, en orden:

1. `pengu fmt --check` sobre `src/`, `examples/` y `tests/`.
2. `pengu check` sobre todos los `.pengu`.
3. `tests/headless.pengu`.
4. `tests/graphics.pengu` solo si hay `DISPLAY`.

Variables útiles:

| Variable | Efecto |
|----------|--------|
| `PENGU` | Binario alternativo, por ejemplo `PENGU=./dist/pengu` |
| `PENGU_SKIP_GRAPHICS=1` | Omite la prueba que abre ventana |
| `TEST_TIMEOUT` | Segundos para headless (60 por defecto) |
| `GRAPHICS_TIMEOUT` | Segundos para graphics (120 por defecto) |

En una sesión sin servidor gráfico:

~~~bash
PENGU_SKIP_GRAPHICS=1 scripts/verify.sh
~~~

## Pruebas

### `tests/headless.pengu`

No abre ventana. Comprueba:

- `TextInput`: contenido inicial, `set`, `clear`, longitud, capacidad y límite.
- Resultados de raygui: `RESULT_*`, `is_pressed`, `is_changed`,
  `is_tab_close`.
- `CameraRig`: construcción, `move_forward`, copia independiente, `set_fovy`,
  matrices de vista/proyección y `camera_look_at`.

Salida esperada:

~~~text
headless: ok
~~~

### `tests/graphics.pengu`

Abre una ventana de 480×320 y se cierra sola tras 20 frames. Comprueba:

- `ImageHandle` generado y sus dimensiones.
- `ImageHandle.to_texture()` y la textura resultante.
- `RenderTextureHandle` y el bloque `with`.
- La fuente por defecto.
- Un modelo creado desde `GenMeshCube`.

Salida esperada:

~~~text
graphics: ok (21 frames)
~~~

Al final deben aparecer los mensajes de descarga del modelo, el framebuffer y
las texturas, y `Window closed successfully`.

## Ejemplos manuales

~~~bash
pengu run examples/smoke.pengu
pengu run examples/window.pengu
pengu run examples/phase0.pengu
pengu run examples/phase1.pengu
pengu run examples/phase2.pengu
pengu run examples/phase3.pengu
pengu run examples/showcase.pengu
~~~

`showcase.pengu` es la demo integrada: ventana, cámara 3D, modelo, textura
generada, render texture, fuente y panel de raygui. Se cierra sola a los 240
frames y guarda `/tmp/pengu-raylib-showcase.png`.

`phase0` a `phase3` se conservan como regresiones por etapa:

| Ejemplo | Cubre |
|---------|-------|
| `phase0` | Copias de recursos, fuente por defecto y orden de destrucción |
| `phase1` | Imágenes, texturas, render textures, shaders, modelos y audio |
| `phase2` | `TextInput`, controles con `mut`, estilos e iconos |
| `phase3` | `CameraRig`, copias y movimientos |

## Comprobaciones puntuales

Formato:

~~~bash
pengu fmt --check src examples tests
~~~

Diagnósticos:

~~~bash
pengu check src examples tests
~~~

Si `pengu check` acepta directorios en tu versión, esos comandos bastan; si no,
pasa la lista de archivos:

~~~bash
pengu check $(find src examples tests -name '*.pengu' | sort)
~~~

## Problemas frecuentes

### `cannot find -lGL` o `cannot find -lX11`

Faltan las cabeceras/bibliotecas de desarrollo de OpenGL/X11 en el sistema.
Instala los paquetes de desarrollo de tu distribución (`libgl1-mesa-dev`,
`libx11-dev`, `libxrandr-dev`, `libxinerama-dev`, `libxcursor-dev`,
`libxi-dev` en Debian/Ubuntu).

### `graphics.pengu` no abre ventana

Comprueba `DISPLAY`:

~~~bash
echo "$DISPLAY"
~~~

Si no hay sesión gráfica, usa `PENGU_SKIP_GRAPHICS=1`. La prueba headless no
necesita ventana.

### La prueba gráfica se queda abierta

El ejemplo tiene un límite de frames; si se cuelga, revisa que el bucle llame a
`end_drawing` y que `should_close` sea falso solo mientras la ventana exista.
`scripts/verify.sh` aplica un timeout.

### Errores de formato en `phase0`

Los ejemplos se formatean con el mismo `pengu` que se usa para verificar. Si
actualizas el formateador, ejecuta:

~~~bash
pengu fmt examples/phase0.pengu
~~~
