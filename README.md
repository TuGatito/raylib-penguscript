# raylib-penguscript

Enlaces crudos de [raylib](https://www.raylib.com/) para PenguScript,
generados con `pengu bindgen`. Incluye cinco módulos independientes:

| Módulo | Cabecera | Funciones |
|--------|----------|-----------|
| `raylib` | `raylib.h` | 620 |
| `raymath` | `raymath.h` | 146 |
| `rcamera` | `rcamera.h` | 12 |
| `rlgl` | `rlgl.h` | 163 |
| `raygui` | `raygui.h` | 61 |

Los archivos `native/*.d.pengu` son la API generada y se usan directamente con
los nombres y tipos de C. Además, `src/raylib_ext.pengu` ofrece una capa
experimental con recursos de ciclo de vida automático: ventana, imágenes,
texturas, render textures, fuentes, shaders, modelos, ondas, sonidos, música y
streams de audio. Es aditiva y no sustituye a los enlaces crudos.

## Requisitos

- [PenguScript](../PenguScript) con `bindgen` y soporte de `--include`.
- `clang` (para regenerar los enlaces).
- Un compilador de C++20 y las bibliotecas de desarrollo de OpenGL/X11, o los
  enlaces de runtime que crea `scripts/setup-linux.sh`.
- raylib `6.5-dev` (commit `881c79bf`) y `raygui` para las versiones
  comprometidas.

## Puesta en marcha (Linux)

~~~sh
# Crea native/lib/linker y, si faltan, construye libraylib.a y libraygui.a.
./scripts/setup-linux.sh

pengu check examples/smoke.pengu
pengu run examples/smoke.pengu
pengu run examples/window.pengu
pengu run examples/phase0.pengu
pengu run examples/phase1.pengu
~~~

`window.pengu` abre una ventana de 900×600 durante 180 frames con texto,
`GuiButton`, `GuiCheckBox` y `GuiTextBox`. `smoke.pengu` no abre ventana:
comprueba versiones, colores, `raymath`, `rlgl` y `rcamera`. `phase0.pengu`
prueba la copia de recursos, la fuente por defecto y el orden de destrucción.
`phase1.pengu` ejercita imágenes, texturas, render textures, fuentes, shaders,
modelos y streams de audio, y verifica que todos se liberan al terminar.

### Capa extendida experimental

~~~pengu
invoke "../raylib-penguscript/native/raylib.d"
invoke "../raylib-penguscript/src/raylib_ext"

main = -> void
  ventana = raylib_ext::Window(800, 450, "hola")
  audio = raylib_ext::AudioDevice()
  fuente = raylib_ext::default_font()
  imagen = raylib_ext::gen_image_checked(64, 64, 8, 8, raylib::RED, raylib::BLUE)
  textura = imagen.to_texture()

  while not ventana.should_close()
    ventana.begin_drawing()
    ventana.clear_background(raylib::RAYWHITE)
    textura.draw(20, 20)
    fuente.draw("hola", raylib::Vector2(float::from(20.0), float::from(100.0)), float::from(20.0), float::from(2.0))
    ventana.end_drawing()
~~~

Los wrappers son copiables: todas las copias comparten el recurso y la última
lo libera. `Window` y `AudioDevice` se declaran primero para que los recursos
mueran antes que la ventana y el dispositivo de audio. Las fábricas
`load_texture`, `load_image`, `load_font`, `load_shader`, `load_model`,
`load_wave`, `load_sound`, `load_music` y `load_audio_stream` envuelven las
funciones `Load*` correspondientes; `render_texture`, `gen_image_*` y
`default_font` cubren los casos habituales sin archivo.

Cada wrapper expone `.raw()` para llamar a la API cruda. La fuente por defecto
se marca como no propia y nunca se descarga. `model_from_mesh` toma posesión de
la malla, mientras que `sound_from_wave` no toma posesión de la onda. Para
casos que no tienen método propio (por ejemplo, `SetShaderValue` o
`UpdateTexture`), usa `.raw()` y las funciones de `raylib`.

| Recurso | Wrapper | Fábrica |
|---------|---------|---------|
| Ventana | `Window` | constructor |
| Audio | `AudioDevice` | constructor |
| Imagen | `ImageHandle` | `load_image`, `gen_image_*` |
| Textura | `TextureHandle` | `load_texture`, `texture_from_image` |
| Render texture | `RenderTextureHandle` | `render_texture`, `render_texture_ex` |
| Fuente | `FontHandle` | `default_font`, `load_font`, `font_from_image` |
| Shader | `ShaderHandle` | `load_shader`, `shader_from_memory` |
| Modelo | `ModelHandle` | `load_model`, `model_from_mesh` |
| Onda | `WaveHandle` | `load_wave`, `wave_from_memory` |
| Sonido | `SoundHandle` | `load_sound`, `sound_from_wave` |
| Música | `MusicHandle` | `load_music`, `music_from_memory` |
| Stream de audio | `AudioStreamHandle` | `load_audio_stream` |

### Bibliotecas nativas

`native/lib/libraylib.a` y `native/lib/libraygui.a` no se versionan
(`native/lib/` está en `.gitignore`). El script los construye si no existen:

~~~sh
make -C ../raylib/src PLATFORM=PLATFORM_DESKTOP
cp ../raylib/src/libraylib.a native/lib/

cc -O2 -c -DRAYGUI_IMPLEMENTATION -I ../raylib/src \
  native/src/raygui_impl.c -o /tmp/raygui.o
ar rcs native/lib/libraygui.a /tmp/raygui.o
~~~

Si el clon de raylib está en otra ruta:

~~~sh
RAYLIB_SRC=/ruta/raylib/src ./scripts/setup-linux.sh
RAYGUI_INCLUDE=/ruta/raylib/src ./scripts/setup-linux.sh
~~~

### Enlaces `libGL.so` / `libX11.so`

En sistemas sin los paquetes `-devel` solo existen `libGL.so.1`,
`libX11.so.6`, etc., y el enlazador no encuentra `-lGL` ni `-lX11`. El script
crea en `native/lib/linker` enlaces con el nombre que espera `-l`, y
`pengu.toml` añade ese directorio con `[native.linux] lib_dirs`. Si tu sistema
ya tiene los paquetes de desarrollo, puedes borrar ese apartado del manifiesto.

## Regenerar los enlaces

Desde la raíz del repositorio:

~~~sh
R=../raylib/src

pengu bindgen "$R/raylib.h" --realm raylib \
  --out native/raylib.d.pengu

pengu bindgen "$R/raymath.h" -I "$R" \
  --base "$R/raylib.h" --base-realm raylib --base-module native/raylib.d \
  --realm raymath --out native/raymath.d.pengu

pengu bindgen "$R/rcamera.h" -I "$R" --include "$R/raylib.h" \
  --base "$R/raylib.h" --base-realm raylib --base-module native/raylib.d \
  --realm rcamera --out native/rcamera.d.pengu

pengu bindgen "$R/rlgl.h" -I "$R" \
  --base "$R/raylib.h" --base-realm raylib --base-module native/raylib.d \
  --realm rlgl --out native/rlgl.d.pengu

pengu bindgen "$R/raygui.h" -I "$R" --include "$R/raylib.h" \
  --base "$R/raylib.h" --base-realm raylib --base-module native/raylib.d \
  --realm raygui --out native/raygui.d.pengu
~~~

`rcamera.h` y `raygui.h` no incluyen `raylib.h`; `--include` lo pre-incluye
para que clang conozca `Vector3`, `Camera`, `Rectangle`, etc. `--base` evita
duplicar esos tipos y los cualifica (`raylib::Rectangle`), y resuelve alias
como `Camera` → `raylib::Camera3D`.

Añade `--check` a cualquiera de los comandos para verificar que el archivo
comprometido sigue al día sin reescribirlo.

## Estructura

~~~
pengu.toml             manifiesto: bibliotecas estáticas y enlaces
src/lib.pengu          módulo que invoca los cinco reinos
src/raylib_ext.pengu   capa experimental de recursos con ciclo de vida
native/raylib.d.pengu  API de raylib
native/raymath.d.pengu API de raymath
native/rcamera.d.pengu API de rcamera
native/rlgl.d.pengu    API de rlgl
native/raygui.d.pengu  API de raygui
native/src/            unidad de implementación de raygui
examples/              smoke, window, phase0 y phase1
scripts/setup-linux.sh prepara bibliotecas y enlaces del sistema
~~~

## Uso desde otro proyecto

Añade el repositorio como dependencia o invoca los módulos por ruta:

~~~pengu
invoke "../raylib-penguscript/native/raylib.d"
invoke "../raylib-penguscript/native/raygui.d"

main = -> void
  raylib::InitWindow(800, 450, "hola")
  while not raylib::WindowShouldClose()
    raylib::BeginDrawing()
    raylib::ClearBackground(raylib::RAYWHITE)
    raylib::DrawText("hola", 20, 20, 20, raylib::DARKGRAY)
    raylib::EndDrawing()
  raylib::CloseWindow()
~~~

El proyecto que consume los enlaces debe enlazar también las bibliotecas
nativas: `native/lib/libraylib.a`, `native/lib/libraygui.a` y las banderas de
`links` de `pengu.toml`.

## Licencia

Los enlaces generados se distribuyen con la licencia Zlib de raylib. Consulta
`LICENSE`.
