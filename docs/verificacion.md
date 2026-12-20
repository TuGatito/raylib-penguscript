<div align="center">

[← Documentación](README.md) · [README principal](../README.md)

</div>

# Verificación

> **Scripts principales:** `scripts/verify.sh` · `scripts/check-bindings.sh` · `scripts/check-contracts.sh` · `scripts/check-runtime-contracts.sh`

Esta página reúne los comandos para comprobar bindings, wrappers, contratos y
metadata de `raylib-penguscript`.

## Contenido

- [Requisitos](#requisitos)
- [Script principal](#script-principal)
- [Pruebas incluidas](#pruebas-incluidas)
- [Auditoría de bindings y `unsafe`](#auditoría-de-bindings-y-unsafe)
- [Ejemplos manuales](#ejemplos-manuales)
- [Uso desde otro proyecto](#uso-desde-otro-proyecto)
- [Problemas frecuentes](#problemas-frecuentes)
- [Pruebas de producción 0.9](#pruebas-de-producción-09)
- [Referencias de seguridad](#referencias-de-seguridad)

---

## Requisitos

- `pengu` 0.4.0 o posterior (en este entorno suele estar en
  `../PenguScript/dist/pengu`; puedes pasarlo con `PENGU=/ruta/pengu`).
- Compilador de C++20 y cabeceras de desarrollo de OpenGL/X11 en Linux.
- Para otros targets: MinGW-w64 (Windows x64), clang/Xcode (macOS), emsdk
  (Emscripten) o NDK + Android SDK (Android). Las capas viven en
  `[native.linux]`, `[native.windows]`, `[native.macos]`, `[native.android]` y
  `[native.emscripten]`.
- No hace falta preparar `.a` ni enlaces locales: raylib `6.5-dev` y raygui
  `5.1-dev` están vendorizados y se compilan con `[native.<os>].c_sources`.
  Tampoco hay scripts de instalación.

## Script principal

```bash
PENGU=/ruta/a/pengu scripts/verify.sh
```

Ejecuta, en orden:

1. `pengu fmt --check` sobre `src/`, `examples/` y `tests/`.
2. `pengu check` sobre todos los `.pengu`.
3. `pengu audit`, `pengu bindgen --check` de los cinco bindings y
   `scripts/check-bindings.sh` (cobertura de funciones frente a las cabeceras
   y correspondencia entre el shim C y su `.d.pengu`).
4. `scripts/check-contracts.sh`: contratos de compilación (constructores
   privados, ausencia de `.raw()`/`begin()` manual, rechazo de `Send`/captura de
   guards y ausencia de `raw<T>`/`unsafe` en firmas públicas).
5. `tests/headless.pengu` (incluye mutación de imágenes y callback de traza),
   `tests/invalid_handles.pengu` (handles inválidos, `try_load_*` y `pengumath`) y
   `tests/callbacks.pengu` (callbacks seguros de traza, audio, procesadores y
   guardado de texto).
6. `tests/graphics.pengu` (incluye mallas, materiales, modelos y
   `TextureHandle.update_from_image`) y `scripts/check-runtime-contracts.sh` solo
   si hay `DISPLAY`; el segundo ejecuta `tests/guard_failures.pengu` (incluye
   imagen inválida al mutar) y exige pánicos controlados con cierre limpio de la
   ventana, incluidos métodos sobre handles inválidos.

Variables: `PENGU`, `PENGU_SKIP_GRAPHICS=1`, `TEST_TIMEOUT`,
`GRAPHICS_TIMEOUT`.

## Pruebas incluidas

### `tests/headless.pengu` (incluye mutación de imágenes y callback de traza)

No abre ventana. Comprueba:

- `TextInput`: contenido inicial, `set`, `clear`, `len`, `capacity` (se mantiene
  >= `max_len` tras `set`/`clear`), `max_len` e `is_empty`.
- Resultados de raygui: `RESULT_*`, `is_pressed`, `is_changed`,
  `is_tab_close`.
- `CameraRig`: construcción, `move_forward`, copia independiente, `set_fovy`,
  matrices de vista/proyección y `camera_look_at`.
- `penguease`: valores representativos de `EaseLinear*`, `EaseQuad*`,
  `EaseCubic*`, `EaseSine*`, `EaseBounceOut`, `EaseElasticOut` y `NoEase`.

Salida esperada: `headless: ok`.

### `tests/graphics.pengu` (incluye mallas, materiales, modelos y `TextureHandle.update_from_image`)

Abre una ventana de 480×320 y se cierra tras 20 frames. Comprueba:

- Imagen generada y `texture_from_image(ventana, imagen)`.
- `RenderTextureHandle.with` con `FrameGuard` y `draw`.
- `default_font(ventana)` y `with_font` (fuente viva durante el callback).
- `model_from_cube`.
- Tooltip dinámico (`set_tooltip` copia el texto), métodos de entrada/dibujo 2D
  y estilos en `tests/fixtures/`: se rechazan `propertyCount` enorme,
  `controlId` fuera de rango, secciones de fuente personalizada y estilos de
  texto con fuente; se aceptan estilos binarios y de texto con propiedades
  válidas (`load_style`/`load_style_from_memory`).

Salida esperada: `graphics: ok (21 frames)` y descarga de modelo, framebuffer,
texturas y ventana.

### `tests/guard_failures.pengu` (incluye imagen inválida al mutar) y `scripts/check-runtime-contracts.sh`

Requieren `DISPLAY`: abren una ventana real y comprueban que fallan con un
pánico controlado, cerrando la ventana limpiamente, un segundo `FrameGuard`,
el anidamiento de `RenderTextureHandle.with`, `CameraRig.with`, `with_shader`
y `with_font`, y `load_style_default` durante `with_font`.

Salida esperada: `contratos de runtime: ok`.

### `scripts/check-contracts.sh`

Genera archivos temporales que deben fallar en `pengu check` y termina con
`contratos: ok`. Protege:

- `penguray::TextureHandle()` y `penguray::FrameGuard()` privados.
- `FontHandle.raw()` inexistente.
- `pengugui::TextInput(...)` privado (se usa `text_input`).
- `RenderTextureHandle.begin()` inexistente (se usa `with`).
- `Window`, `AudioDevice`, handles y `CameraRig` rechazados como `Send`
  (`E0609`/`E0513`); capturar `ref<FrameGuard>` en un hilo falla con `E0607`.
- Las firmas públicas de los wrappers no contienen `raw<T>` ni `unsafe`.

## Auditoría de bindings y `unsafe`

```bash
pengu audit
pengu audit --unsafe
```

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
wrappers para revisión. El shim C incluye `_Static_assert` de layout de 64 bits
(LP64/LLP64) de las estructuras que cruza o expone la capa nativa (`Image`, `Texture`, `Font`,
`AudioStream`, `RenderTexture`, `Color`, vectores, `Matrix`, `Rectangle`,
`Camera3D`, `Camera2D`, `Mesh`, `Shader`, `Material`, `Model`,
`ModelAnimation`, `Ray`, `RayCollision`, `BoundingBox`, `Wave`, `Sound`,
`Music`, `GuiStyleProp`): si una cabecera cambia el ABI, la compilación falla.
`pengucam` delega las operaciones de `Camera3D` en el shim C por valor, sin
`raw<T>` propio. En Linux x64 con `cc`/`g++` se puede intentar además una
pasada de sanitizers con `PENGU_CFLAGS` y `PENGU_CXXFLAGS`:

```bash
PENGU_CFLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g" \
PENGU_CXXFLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g" \
  pengu run tests/headless.pengu
```

(Incluye mutación de imágenes y callback de traza.)

> [!NOTE]
> La primera compilación con sanitizers recompila raylib y raygui desde
> `vendor/` y puede tardar varios minutos.

## Ejemplos manuales

```bash
pengu run examples/smoke.pengu
pengu run examples/window.pengu
pengu run examples/phase0.pengu
pengu run examples/phase1.pengu
pengu run examples/phase2.pengu
pengu run examples/phase3.pengu
pengu run examples/showcase.pengu
```

Los ejemplos usan la API segura con `begin_frame()`/`FrameGuard`; los
callbacks de `with`, `with_shader` y `with_font` reciben
`ref<penguray::FrameGuard>`.

## Uso desde otro proyecto

```sh
pengu add file:///ruta/a/raylib-penguscript --version "^0.5.0"
```

En un proyecto nuevo, importa las rutas instaladas:

```pengu
invoke "raylib_penguscript/native/raylib.d" as rl
invoke "raylib_penguscript/src/penguray"
invoke "raylib_penguscript/src/pengugui"
invoke "raylib_penguscript/src/pengucam"
invoke "raylib_penguscript/src/pengumath"
```

`pengu add` resuelve la dependencia, crea `pengu.lock` y el consumidor compila
las fuentes vendorizadas con `[native].c_sources`. Comprueba con
`pengu install --frozen` y `pengu audit` en el proyecto consumidor. Los
wrappers seguros funcionan en el proyecto `kind = "pengu"` por defecto; si el
consumidor llama directamente a los bindings crudos con `unsafe`, debe cambiar
su paquete a `kind = "cpp"` o `"hybrid"` y volver a ejecutar `pengu install`,
porque `pengu audit` prohíbe `unsafe`/`extern`/`raw` en `kind = "pengu"`.

## Problemas frecuentes

<details>
<summary><b><code>cannot find -lGL</code> o <code>cannot find -lX11</code></b></summary>

Instala las cabeceras y bibliotecas de desarrollo de OpenGL/X11 de tu
distribución (por ejemplo `libgl1-mesa-dev libx11-dev libxrandr-dev
libxinerama-dev libxcursor-dev libxi-dev`). El manifiesto enlaza esas
bibliotecas del sistema; ya no hay `native/lib/linker` ni `.a`.

</details>

<details>
<summary><b><code>no se pudo abrir la ventana (ya hay otra ventana activa...)</code></b></summary>

Solo puede existir un `Window` vivo por proceso. Si otro `Window` o un recurso
GPU que lo retiene sigue vivo, el segundo constructor falla con pánico; deja
caer el primero o declara el nuevo después de destruirlo.

</details>

<details>
<summary><b><code>no se pudo abrir el dispositivo de audio</code></b></summary>

Igual que la ventana: `AudioDevice` es único por proceso. Los recursos de audio
guardan `shared<AudioState>`, así que el dispositivo no se cierra hasta que se
liberan.

</details>

<details>
<summary><b><code>graphics.pengu</code> no abre ventana</b></summary>

Comprueba `DISPLAY`; sin sesión gráfica usa `PENGU_SKIP_GRAPHICS=1`. La prueba
headless no necesita ventana.

</details>

<details>
<summary><b>Errores de formato</b></summary>

Los ejemplos se formatean con el mismo `pengu` usado para verificar. Si
actualizas el formateador, ejecuta:

```bash
pengu fmt examples/phase0.pengu
```

</details>

## Pruebas de producción 0.9

- `tests/audio_runtime.pengu`: dispositivo real, callbacks de stream en
  8/16/32 bits y procesadores de stream y mezcla. Usa `PENGU_SKIP_AUDIO=1`
  para omitirla en máquinas sin audio.
- `tests/stress.pengu`: ciclos de creación/mutación/liberación de imágenes y
  utilidades aleatorias.
- `tests/benchmark.pengu` + `scripts/benchmark.sh`: benchmark headless
  reproducible de mutaciones de imagen y lectura masiva de colores.
- `examples/game_slice.pengu`: vertical slice 2D con cámara, colisiones, HUD y
  RAII.
- `tests/stress_graphics.pengu`: estrés 3D con instancing, reciclado de modelos
  y 45 frames reales.
- `tests/benchmark_graphics.pengu` + `scripts/benchmark_graphics.sh`:
  benchmark 3D con 256 instancias por frame.
- `tests/animation_runtime.pengu`: GLB mínimo vendorizado con animación
  skeletal, actualización, mezcla y dibujo real; incluye escenario de
  incompatibilidad en los contratos de runtime.
- `.github/workflows/verify.yml`: CI Linux con Xvfb; ejecuta `verify.sh` y el
  benchmark 3D (omite audio con `PENGU_SKIP_AUDIO=1`).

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
- `set_tooltip` copia el texto; `load_style`/`load_style_from_memory` validan
  la estructura `.rgs` (cabecera, longitudes, ids de control/propiedad y
  secciones de fuente) y aplican solo propiedades validadas con `GuiSetStyle`,
  sin pasar por el parser nativo inseguro de raygui. Los estilos con fuente
  personalizada se rechazan y se usa `with_font`. `rp_load_font_ex_utf8` valida
  UTF-8 estricto.
- El shim C de cámara recibe y devuelve `Camera3D` por valor; `CameraRig` no
  contiene `raw<T>` ni `unsafe` en su API pública.
- `src/pengumath.pengu` envuelve las 146 funciones de `raymath` sin
  `raw<T>`/`unsafe`; las tres funciones con punteros de salida devuelven runes
  de resultado.
- Los métodos de acción sobre handles inválidos fallan con pánico antes de
  llamar a raylib; `save`/`save_as_code` devuelven `false`. Los argumentos
  flotantes validados rechazan `NaN`/infinito y el tamaño de fuente está
  acotado a `1..4096`.
- Los parsers de archivos/estilo de raylib/raygui y el código nativo de
  terceros siguen siendo la frontera no confiable del binding.

---

<div align="center">

[← pengulights](pengulights.md) · [Índice de docs](README.md) · [README principal](../README.md)

</div>
