# raylib-penguscript

Bindings de [raylib](https://www.raylib.com/) para PenguScript 0.4.0 o
posterior, generados con `pengu bindgen` y acompañados de una capa segura de
recursos y controles.

| Módulo | Cabecera | Funciones |
|--------|----------|----------:|
| `raylib` | `raylib.h` | 620 |
| `raymath` | `raymath.h` | 146 |
| `rcamera` | `rcamera.h` | 12 |
| `rlgl` | `rlgl.h` | 164 |
| `raygui` | `raygui.h` | 61 |

`native/*.d.pengu` es la frontera cruda generada: conserva los nombres y tipos
de C y requiere `unsafe` para llamar a cualquier función `extern`, tal como
exige PenguScript 0.4.0. Encima hay tres capas seguras:

- `src/raylib_ext.pengu`: ventana única, `AudioDevice` único, recursos con
  liberación automática y contexto de vida, `FrameGuard` RAII y validación de
  argumentos.
- `src/raygui_ext.pengu`: `TextInput` acotado, controles con `mut`, estilos,
  iconos y tooltip copiado; todas las operaciones exigen un `FrameGuard`.
- `src/rcamera_ext.pengu`: `CameraRig`, cámara 3D por valor con modo 3D RAII.

La API pública de estas capas no expone `raw<T>`, no exige `unsafe`, no tiene
métodos `.raw()` y los constructores que aceptaban handles nativos son
privados: los recursos solo se crean desde fábricas validadas. Para operaciones
avanzadas no envueltas se puede usar la API cruda de `native/*.d.pengu` dentro
de un bloque `unsafe` explícito.

## Documentación

| Guía | Contenido |
|------|-----------|
| [docs/raylib_ext.md](docs/raylib_ext.md) | Contexto, ownership, guards, recursos y límites de `raylib_ext` |
| [docs/raygui_ext.md](docs/raygui_ext.md) | `TextInput`, controles, tooltip, estilos e hilos |
| [docs/rcamera_ext.md](docs/rcamera_ext.md) | `CameraRig`, modo 3D RAII y límites |
| [docs/verificacion.md](docs/verificacion.md) | Tests, contratos, audit y solución de problemas |

## Requisitos

- PenguScript 0.4.0 o posterior (`pengu`).
- Un compilador de C++20 y las cabeceras de desarrollo de OpenGL/X11 en Linux.
- raylib `6.5-dev` (commit `13c0b0b0`) y raygui `5.1-dev` (commit `592ca127`)
  vendorizados en `vendor/` y compilados mediante `[native].c_sources`. No
  hacen falta archivos `.a` ni scripts de preparación.
- `clang` solo es necesario para regenerar los enlaces.

## Puesta en marcha

~~~sh
pengu check examples/smoke.pengu
pengu run examples/smoke.pengu
pengu run examples/window.pengu
pengu run examples/phase0.pengu
pengu run examples/phase1.pengu
pengu run examples/phase2.pengu
pengu run examples/phase3.pengu
pengu run examples/showcase.pengu
~~~

`scripts/verify.sh` ejecuta formato, diagnósticos, contratos de compilación,
`tests/headless.pengu` y, si hay `DISPLAY`, `tests/graphics.pengu`.

## Uso seguro desde otro proyecto

~~~sh
pengu add https://github.com/TuGatito/raylib-penguscript --version "^0.4.0"
~~~

~~~pengu
invoke "std/raylib_penguscript/native/raylib.d" as rl
invoke "std/raylib_penguscript/src/raylib_ext"

main = -> void
  ventana = raylib_ext::Window(800, 450, "hola")
  imagen = raylib_ext::gen_image_checked(64, 64, 8, 8, rl::RED, rl::BLUE)
  textura = raylib_ext::texture_from_image(ventana, imagen)
  fuente = raylib_ext::default_font(ventana)

  while not ventana.should_close()
    marco = ventana.begin_frame()
    marco.clear_background(rl::RAYWHITE)
    textura.draw(ref(marco), 20, 20)
    fuente.draw(ref(marco), "hola", rl::Vector2(float::from(20.0), float::from(100.0)), float::from(20.0), float::from(2.0))
~~~

El paquete compila raylib y raygui desde `vendor/` con el proyecto consumidor;
no requiere descargar nada ni ejecutar scripts de instalación.

## Seguridad y límites

- **Contexto de ventana/audio**: `Window` y `AudioDevice` son instancias
  únicas (guard atómico en el shim C). Los recursos GPU guardan
  `shared<WindowState>` y los de audio `shared<AudioState>`, de modo que el
  recurso se libera antes de cerrar la ventana/dispositivo aunque se mueva la
  variable original.
- **Guards RAII**: `Window.begin_frame()` devuelve un `FrameGuard` que llama a
  `EndDrawing` al salir del ámbito. `RenderTextureHandle.with`,
  `CameraRig.with`, `raylib_ext::with_shader` y `raylib_ext::with_font` usan
  guardas locales que restauran el estado aunque el callback termine por un
  pánico. Los guards comprueban en C que el frame está activo y rechazan
  anidamientos (un segundo frame, modo de textura, modo 3D, shader o fuente GUI
  simultáneo provoca pánico antes de entrar en raylib). Cambiar el estilo de
  raygui con `load_style*` mientras `with_font` está activo también se rechaza,
  porque raygui descargaría la textura de la fuente prestada. No existen
  `begin_drawing`/`end_drawing`, `begin_mode`/`end_mode` ni `begin`/`end`
  manuales en la API segura.
- **Hilos**: `Window`/`AudioDevice` y los recursos que guardan su
  `shared<*State>` no son `Send`; las funciones de dibujo y raygui exigen
  `ref<FrameGuard>`. Las operaciones gráficas deben ejecutarse en el hilo que
  posee la ventana (afinidad OpenGL/raylib). `CameraRig` y los datos puros
  siguen siendo valores copiables.
- **Buffers**: `TextInput` mantiene capacidad fija tras `set`/`clear`; el shim
  C acota `GuiValueBoxFloat` a un temporal de 64 bytes (raygui escribe hasta
  32), garantiza NUL y rechaza `max_len <= 0` o textos que no quepan. Los
  loaders de memoria validan longitudes y formatos antes de llamar a raylib.
- **Audio**: `music_from_memory` conserva una copia propia del archivo porque
  los decodificadores de raylib retienen punteros; la lista de copias propias,
  el flag de dispositivo de audio y el cierre de ventana se protegen con
  atómicos/mutex en C. `AudioStreamHandle.update` exige una longitud PCM exacta
  (`frames * channels * sampleSize/8`) y `load_audio_stream` valida tasa,
  profundidad (8/16/32) y canales (1..8).
- **raygui**: `set_tooltip` copia el texto en C en lugar de guardar un puntero
  temporal; `load_style_from_memory` rechaza buffers cortos o sin firma `rGS `.
  El contenido interno de estilos y archivos malformados es la frontera no
  confiable de los parsers nativos de raylib/raygui.
- **ABI**: el shim C incluye `_Static_assert` de layout LP64 para las
  estructuras que cruza; el paquete está probado en Linux x64.
- **Límites**: no se envuelven las 620 funciones de raylib (materiales,
  uniforms avanzados, etc.); para eso queda la API cruda con `unsafe`
  explícito. No hay soporte Verificado para Android/wasm; el binding generado
  apunta a Linux x64 LP64.

## Estructura

~~~
pengu.toml             manifiesto, binding multi-upstream y compilación nativa
pengu.lock             lock del paquete
vendor/raylib/         fuentes y cabeceras raylib 6.5-dev (13c0b0b0)
vendor/raygui/         raygui 5.1-dev (592ca127)
native/*.d.pengu       bindings generados (5) + shim propio de utilidades
native/src/            wrappers de compilación raylib/raygui y shim seguro C
src/lib.pengu          módulo que invoca los cinco reinos crudos
src/raylib_ext.pengu   recursos, ventana/audio, guards y API segura
src/raygui_ext.pengu   controles, TextInput, estilos e iconos
src/rcamera_ext.pengu  CameraRig y modo 3D RAII
examples/              smoke, window, phase0-3 y showcase
tests/                 headless.pengu y graphics.pengu
docs/                  guías de las capas y de verificación
scripts/verify.sh      formato, diagnósticos, contratos y tests
scripts/check-contracts.sh  pruebas de compilación que deben fallar
~~~

## Regenerar los enlaces

Los `.d.pengu` generados y sus hashes en `[binding.generated]` deben
mantenerse sincronizados. Usa las cabeceras vendorizadas como entrada:

~~~sh
R=vendor/raylib/src
pengu bindgen "$R/raylib.h" --realm raylib --out native/raylib.d.pengu
pengu bindgen "$R/raymath.h" -I "$R" \
  --base "$R/raylib.h" --base-realm raylib --base-module native/raylib.d \
  --realm raymath --out native/raymath.d.pengu
pengu bindgen "$R/rcamera.h" -I "$R" --include "$R/raylib.h" \
  --base "$R/raylib.h" --base-realm raylib --base-module native/raylib.d \
  --realm rcamera --out native/rcamera.d.pengu
pengu bindgen "$R/rlgl.h" -I "$R" \
  --base "$R/raylib.h" --base-realm raylib --base-module native/raylib.d \
  --realm rlgl --out native/rlgl.d.pengu
pengu bindgen "vendor/raygui/raygui.h" -I "$R" --include "$R/raylib.h" \
  --base "$R/raylib.h" --base-realm raylib --base-module native/raylib.d \
  --realm raygui --out native/raygui.d.pengu
~~~

Añade `--check` si tu versión de `pengu bindgen` lo admite, y ejecuta
`pengu audit` tras actualizar los hashes.

## Licencia

raylib y raygui se distribuyen bajo Zlib (ver `vendor/*/LICENSE`). Los
bindings y wrappers de este repositorio se distribuyen bajo Zlib.
