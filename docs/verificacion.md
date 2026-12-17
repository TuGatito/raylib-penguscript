# Verificación

Esta página reúne los comandos para comprobar bindings, wrappers, contratos y
metadata de `raylib-penguscript`.

## Requisitos

- `pengu` 0.4.0 o posterior (en este entorno suele estar en
  `../PenguScript/dist/pengu`; puedes pasarlo con `PENGU=/ruta/pengu`).
- Compilador de C++20 y cabeceras de desarrollo de OpenGL/X11 en Linux.
- No hace falta preparar `.a` ni enlaces locales: raylib `6.5-dev` y raygui
  `5.1-dev` están vendorizados y se compilan con `[native].c_sources`. Tampoco
  hay scripts de instalación.

## Script principal

~~~bash
PENGU=/ruta/a/pengu scripts/verify.sh
~~~

Ejecuta, en orden:

1. `pengu fmt --check` sobre `src/`, `examples/` y `tests/`.
2. `pengu check` sobre todos los `.pengu`.
3. `scripts/check-contracts.sh`: pruebas de compilación que deben fallar
   (constructores privados de handles/guards, ausencia de `.raw()` y de
   `begin()` manual de render texture, constructor privado de `TextInput`).
4. `tests/headless.pengu`.
5. `tests/graphics.pengu` solo si hay `DISPLAY`.

Variables: `PENGU`, `PENGU_SKIP_GRAPHICS=1`, `TEST_TIMEOUT`,
`GRAPHICS_TIMEOUT`.

## Pruebas incluidas

### `tests/headless.pengu`

No abre ventana. Comprueba:

- `TextInput`: contenido inicial, `set`, `clear`, `len`, `capacity` (se mantiene
  >= `max_len` tras `set`/`clear`), `max_len` e `is_empty`.
- Resultados de raygui: `RESULT_*`, `is_pressed`, `is_changed`,
  `is_tab_close`.
- `CameraRig`: construcción, `move_forward`, copia independiente, `set_fovy`,
  matrices de vista/proyección y `camera_look_at`.

Salida esperada: `headless: ok`.

### `tests/graphics.pengu`

Abre una ventana de 480×320 y se cierra tras 20 frames. Comprueba:

- Imagen generada y `texture_from_image(ventana, imagen)`.
- `RenderTextureHandle.with` con `FrameGuard` y `draw`.
- `default_font(ventana)` y `with_font` (fuente viva durante el callback).
- `model_from_cube`.
- Tooltip dinámico (`set_tooltip` copia el texto) y rechazo de estilos en
  memoria vacíos o demasiado cortos (`load_style_from_memory` devuelve
  `false`).

Salida esperada: `graphics: ok (21 frames)` y descarga de modelo, framebuffer,
texturas y ventana.

### `scripts/check-contracts.sh`

Genera archivos temporales que deben fallar en `pengu check` y termina con
`contratos: ok`. Protege:

- `raylib_ext::TextureHandle()` y `raylib_ext::FrameGuard()` privados.
- `FontHandle.raw()` inexistente.
- `raygui_ext::TextInput(...)` privado (se usa `text_input`).
- `RenderTextureHandle.begin()` inexistente (se usa `with`).

## Auditoría de bindings y `unsafe`

~~~bash
pengu audit
pengu audit --unsafe
~~~

`pengu audit` verifica el lock, los dos upstreams vendorizados (`raylib` y
`raygui` con sus checksums de árbol) y los cinco `.d.pengu` generados. La
metadata vive en `pengu.toml`:

- `[binding.upstreams.raylib]`: versión `6.5-dev`, commit `13c0b0b0`,
  licencia Zlib, `vendored = "vendor/raylib"`.
- `[binding.upstreams.raygui]`: versión `5.1-dev`, commit `592ca127`, licencia
  Zlib, `vendored = "vendor/raygui"`.
- `[binding.generated]`: SHA-256 de `native/raylib.d.pengu`,
  `raymath.d.pengu`, `rcamera.d.pengu`, `rlgl.d.pengu` y `raygui.d.pengu`.
  `native/raylib_pengu_extra.d.pengu` es el shim propio, no generado.

`pengu audit --unsafe` inventaría los usos de `unsafe`/`extern`/`raw` de los
wrappers para revisión. El shim C incluye `_Static_assert` de layout LP64 de
las estructuras que cruza (`Image`, `Texture`, `Font`, `AudioStream`,
`RenderTexture`, `Color`, vectores): si una cabecera cambia el ABI, la
compilación falla. En Linux x64 con `cc`/`g++` se puede intentar además una
pasada de sanitizers con `PENGU_CFLAGS` y `PENGU_CXXFLAGS`:

~~~bash
PENGU_CFLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g" \
PENGU_CXXFLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g" \
  pengu run tests/headless.pengu
~~~

La primera compilación con sanitizers recompila raylib y raygui desde
`vendor/` y puede tardar varios minutos.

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

Los ejemplos usan la API segura con `begin_frame()`/`FrameGuard`; los
callbacks de `with`, `with_shader` y `with_font` reciben
`ref<raylib_ext::FrameGuard>`.

## Uso desde otro proyecto

~~~sh
pengu add file:///ruta/a/raylib-penguscript --version "^0.4.0"
~~~

En un proyecto nuevo, importa las rutas instaladas:

~~~pengu
invoke "std/raylib_penguscript/native/raylib.d" as rl
invoke "std/raylib_penguscript/src/raylib_ext"
invoke "std/raylib_penguscript/src/raygui_ext"
invoke "std/raylib_penguscript/src/rcamera_ext"
~~~

`pengu add` resuelve la dependencia, crea `pengu.lock` y el consumidor compila
las fuentes vendorizadas con `[native].c_sources`. Comprueba con
`pengu install --frozen` y `pengu audit` en el proyecto consumidor.

## Problemas frecuentes

### `cannot find -lGL` o `cannot find -lX11`

Instala las cabeceras y bibliotecas de desarrollo de OpenGL/X11 de tu
distribución (por ejemplo `libgl1-mesa-dev libx11-dev libxrandr-dev
libxinerama-dev libxcursor-dev libxi-dev`). El manifiesto enlaza esas
bibliotecas del sistema; ya no hay `native/lib/linker` ni `.a`.

### `no se pudo abrir la ventana (ya hay otra ventana activa...)`

Solo puede existir un `Window` vivo por proceso. Si otro `Window` o un recurso
GPU que lo retiene sigue vivo, el segundo constructor falla con pánico; deja
caer el primero o declara el nuevo después de destruirlo.

### `no se pudo abrir el dispositivo de audio`

Igual que la ventana: `AudioDevice` es único por proceso. Los recursos de audio
guardan `shared<AudioState>`, así que el dispositivo no se cierra hasta que se
liberan.

### `graphics.pengu` no abre ventana

Comprueba `DISPLAY`; sin sesión gráfica usa `PENGU_SKIP_GRAPHICS=1`. La prueba
headless no necesita ventana.

### Errores de formato

Los ejemplos se formatean con el mismo `pengu` usado para verificar. Si
actualizas el formateador, ejecuta:

~~~bash
pengu fmt examples/phase0.pengu
~~~

## Referencias de seguridad

- `Window`/`AudioDevice` únicos con guard atómico en C; recursos GPU y de audio
  retienen `shared<WindowState>`/`shared<AudioState>` para ordenar su
  destrucción antes de cerrar el contexto.
- Handles con constructor/campos privados; solo se crean desde fábricas que
  validan argumentos. Sin `.raw()`, sin `raw<T>` en la API segura y sin
  constructores públicos de estados.
- `FrameGuard`, `RenderTextureHandle.with`, `CameraRig.with`,
  `with_shader` y `with_font` son RAII y restauran estado al salir por pánico.
  El shim C comprueba con flags atómicos que el frame está activo y que no se
  anidan dos guards del mismo tipo; cargar estilos de raygui durante
  `with_font` falla con pánico para no descargar la fuente prestada.
- `TextInput` mantiene buffer fijo; `value_box_float` usa temporal acotado;
  los shims garantizan NUL.
- `music_from_memory` copia el archivo (decodificadores retienen punteros) y
  protege su lista con un mutex; `AudioStreamHandle.update` exige bytes PCM
  exactos; `load_audio_stream` valida formato. Los flags de ventana/audio usan
  `atomic_bool`/`atomic_exchange` para abrir/cerrar una sola vez sin estado
  obsoleto, y el tooltip copiado se protege con mutex.
- `set_tooltip` copia el texto; `load_style_from_memory` valida longitud y
  firma antes de cruzar a raygui.
- Los parsers de archivos/estilo de raylib/raygui y el código nativo de
  terceros siguen siendo la frontera no confiable del binding.
