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
los nombres y tipos de C. Además hay tres capas experimentales, aditivas y
opcionales:

- `src/raylib_ext.pengu`: recursos de ciclo de vida automático (ventana,
  imágenes, texturas, render textures, fuentes, shaders, modelos, ondas,
  sonidos, música y streams de audio).
- `src/raygui_ext.pengu`: controles con estado (`TextInput`), funciones que
  aceptan `mut` en lugar de punteros crudos, estilos tipados y resultados con
  bits.
- `src/rcamera_ext.pengu`: `CameraRig`, una cámara 3D por valor con métodos
  seguros para mover, rotar, consultar ejes y obtener matrices.

No sustituyen a los enlaces crudos: `.raw()`, `raygui::Gui*` y
`rcamera::Camera*` siguen disponibles para cualquier función que no tenga
wrapper.

## Documentación

| Guía | Contenido |
|------|-----------|
| [docs/raylib_ext.md](docs/raylib_ext.md) | Recursos, ciclo de vida, fábricas y límites de `raylib_ext` |
| [docs/raygui_ext.md](docs/raygui_ext.md) | `TextInput`, controles con `mut`, estilos e iconos |
| [docs/rcamera_ext.md](docs/rcamera_ext.md) | `CameraRig`, movimientos, matrices y modo 3D |
| [docs/verificacion.md](docs/verificacion.md) | Tests, `scripts/verify.sh` y solución de problemas |

## Requisitos

- PenguScript 0.4.0 o posterior.
- Un compilador de C++20 y las cabeceras de desarrollo de OpenGL/X11 en Linux.
  Las fuentes de raylib `6.5-dev` (commit `881c79bf`) y raygui `5.0`
  (commit `020a61be`) están vendorizadas en `vendor/` y se compilan con el
  proyecto; no hacen falta archivos `.a` ni scripts de preparación.
- `clang` solo es necesario para regenerar los enlaces con `pengu bindgen`.

## Puesta en marcha (Linux)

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

`window.pengu` abre una ventana de 900×600 durante 180 frames con texto,
`GuiButton`, `GuiCheckBox` y `GuiTextBox`. `smoke.pengu` no abre ventana:
comprueba versiones, colores, `raymath`, `rlgl` y `rcamera`. `phase0.pengu`
prueba la copia de recursos, la fuente por defecto y el orden de destrucción.
`phase1.pengu` ejercita imágenes, texturas, render textures, fuentes, shaders,
modelos y streams de audio, y verifica que todos se liberan al terminar.
`phase2.pengu` usa `TextInput`, controles con `mut`, estilos tipados e iconos de
raygui, y comprueba el buffer fuera de la ventana. `phase3.pengu` mueve y rota
una `CameraRig` alrededor de un cubo y demuestra que copiar la cámara no altera
el original.

`showcase.pengu` es la demo integrada: ventana, cámara, cubo, rejilla, imagen
generada, textura, render texture, fuente, panel de raygui con `TextInput`,
checkbox, slider, barra de progreso y botón de reinicio. Se cierra sola a los
240 frames y guarda una captura en `/tmp/pengu-raylib-showcase.png`.

### Verificación

~~~sh
./scripts/verify.sh
~~~

El script comprueba formato, diagnósticos, los tests sin ventana y, si hay
`DISPLAY`, los tests gráficos. Usa `PENGU_SKIP_GRAPHICS=1` para omitir la
ventana, `PENGU=/ruta/pengu` para elegir el binario y `TEST_TIMEOUT` /
`GRAPHICS_TIMEOUT` para ajustar los límites. Los detalles están en
[docs/verificacion.md](docs/verificacion.md).

### Capa extendida experimental

~~~pengu
invoke "../raylib-penguscript/native/raylib.d"
invoke "../raylib-penguscript/src/raylib_ext"

main = -> void
  ventana = raylib_ext::Window(800, 450, "hola")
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
mueran antes que la ventana y el dispositivo de audio. La API pública no exige
`unsafe` ni expone `raw<T>`: los datos en memoria se pasan como `string` y las
operaciones de dibujo frecuentes tienen atajos seguros (`draw_text`,
`clear_background`, `draw_grid`, `gen_mesh_cube`, `begin_shader_mode` y
`end_shader_mode`). Las fábricas
`load_texture`, `load_image`, `load_font`, `load_shader`, `load_model`,
`load_wave`, `load_sound`, `load_music` y `load_audio_stream` envuelven las
funciones `Load*` correspondientes; `render_texture`, `gen_image_*` y
`default_font` cubren los casos habituales sin archivo.

Cada wrapper expone `.raw()` como préstamo para consultar el handle nativo; sus
copias no transfieren propiedad. La fuente por defecto se marca como no propia
y nunca se descarga. `model_from_mesh` toma posesión de la malla, mientras que
`sound_from_wave` no toma posesión de la onda. Para llamar a funciones crudas
que no tengan método propio hay que envolver la llamada en `unsafe` en el
código consumidor; la capa extendida recomienda usar sus atajos seguros.

| Recurso | Wrapper | Fábrica |
|---------|---------|---------|
| Ventana | `Window` | constructor |
| Audio | `AudioDevice` | constructor |
| Imagen | `ImageHandle` | `load_image`, `gen_image_*` |
| Textura | `TextureHandle` | `load_texture`, `texture_from_image` |
| Render texture | `RenderTextureHandle` | `render_texture`, `render_texture_ex` |
| Fuente | `FontHandle` | `default_font`, `load_font`, `load_font_ex`, `font_from_image` |
| Shader | `ShaderHandle` | `load_shader`, `shader_from_memory` |
| Modelo | `ModelHandle` | `load_model`, `model_from_mesh` |
| Onda | `WaveHandle` | `load_wave`, `wave_from_memory` |
| Sonido | `SoundHandle` | `load_sound`, `sound_from_wave` |
| Música | `MusicHandle` | `load_music`, `music_from_memory` |
| Stream de audio | `AudioStreamHandle` | `load_audio_stream` |

### Capa raygui experimental

`raygui_ext` evita repetir `mut ref(ffi::CString)` y `raw<T>(ref(...))` en cada
control. `TextInput` guarda el buffer y su tamaño máximo; el resto de funciones
reciben `mut` y actualizan la variable del llamador.

~~~pengu
invoke "std/io"
invoke "../raylib-penguscript/native/raylib.d" as rl
invoke "../raylib-penguscript/native/raygui.d" as gui
invoke "../raylib-penguscript/src/raygui_ext"

main = -> void
  mut nombre = raygui_ext::text_input("PenguScript", 128)
  mut activo = true

  raygui_ext::set_default_style(gui::GuiDefaultProperty::TEXT_SIZE, 18)

  if raygui_ext::is_changed(raygui_ext::checkbox(
    rl::Rectangle(float::from(20.0), float::from(20.0), float::from(30.0), float::from(30.0)),
    "activo",
    mut activo
  ))
    io::println("activo: #{activo}")

  if nombre.textbox(rl::Rectangle(float::from(20.0), float::from(60.0), float::from(240.0), float::from(32.0))) == raygui_ext::RESULT_CHANGED
    io::println("texto: #{nombre.text()}")
~~~

`TextInput` expone `text`, `set`, `clear`, `len`, `capacity`, `max_len`,
`is_empty`, `textbox`, `textbox_readonly`, `value_box_float` e `input_box`.
Los resultados de raygui se comprueban con `RESULT_NONE`, `RESULT_PRESSED`,
`RESULT_CHANGED`, `RESULT_TAB_CLOSE`, `is_pressed`, `is_changed` e
`is_tab_close`.

| Grupo | Funciones |
|-------|-----------|
| Buffer | `text_input`, `TextInput` |
| Controles | `label`, `button`, `label_button`, `toggle`, `checkbox`, `combo_box`, `value_box`, `spinner`, `slider`, `slider_bar`, `progress_bar`, `status_bar`, `panel`, `group_box`, `line`, `window_box`, `dummy_rec`, `list_view`, `tab_bar`, `message_box` |
| Color | `color_picker`, `color_panel`, `color_bar_alpha`, `color_bar_hue`, `color_picker_hsv`, `color_panel_hsv` |
| Estilos | `set_control_style`, `get_control_style`, `set_default_style`, `get_default_style`, `set_alpha`, `set_state`, `get_state`, `enable`, `disable`, `lock`, `unlock`, `is_locked`, `set_font`, `get_font`, `load_style*` |
| Iconos | `icon_text`, `draw_icon`, `set_icon_scale`, `get_text_width` |

Los controles que no aparecen en la tabla se pueden llamar desde
`raygui::Gui*`; la capa es aditiva.

### Capa rcamera experimental

`raylib::Camera3D` es un valor, pero `rcamera` recibe `raw<Camera3D>` y obliga a
`unsafe` en cada operación. `CameraRig` guarda la cámara por valor y expone los
movimientos como métodos seguros. Se llama `CameraRig` para no chocar con el
alias `Camera` de raylib.

~~~pengu
invoke "../raylib-penguscript/native/raylib.d" as rl
invoke "../raylib-penguscript/src/raylib_ext"
invoke "../raylib-penguscript/src/rcamera_ext"

main = -> void
  ventana = raylib_ext::Window(800, 450, "Cámara")
  mut camara = rcamera_ext::camera_look_at(
    rl::Vector3(float::from(3.5), float::from(2.5), float::from(3.5)),
    rl::Vector3(float::from(0.0), float::from(0.0), float::from(0.0))
  )

  camara.move_forward(float::from(0.5), true)
  camara.yaw(float::from(10.0), true)

  dibujar = () -> void
    raylib_ext::draw_grid(20, float::from(1.0))

  ventana.begin_drawing()
  ventana.clear_background(rl::RAYWHITE)
  camara.with(dibujar)
  ventana.end_drawing()
~~~

| Grupo | Miembros |
|-------|----------|
| Fábricas | `camera`, `camera_look_at` |
| Campos | `position`, `target`, `up`, `fovy`, `projection`, `set_position`, `set_target`, `look_at`, `set_up`, `set_fovy`, `set_projection` |
| Ejes | `forward`, `up_vector`, `right` |
| Movimiento | `move_forward`, `move_up`, `move_right`, `move_to_target`, `yaw`, `pitch`, `roll` |
| Matrices y modo 3D | `view_matrix`, `projection_matrix`, `begin_mode`, `end_mode`, `with` |
| Escape hatch | `raw` |

Copiar una `CameraRig` copia sus campos: modificar la copia no altera la
original.

### Biblioteca nativa vendorizada

Las fuentes de raylib y raygui viven en `vendor/raylib` y `vendor/raygui`, con
sus licencias. `pengu.toml` las compila mediante `[native].c_sources` y
`include_dirs`; no se versionan `.a` ni hace falta ejecutar scripts de
instalación. En Linux el sistema debe aportar las cabeceras de desarrollo de
OpenGL/X11 y los enlaces que declara `links`. El manifiesto fija los commits y
checksums de cada upstream en `[binding.upstreams.*]` y los SHA-256 de los
`.d.pengu` en `[binding.generated]`.

## Regenerar los enlaces

Desde la raíz del repositorio:

~~~sh
R=vendor/raylib/src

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

pengu bindgen "vendor/raygui/raygui.h" -I "$R" --include "$R/raylib.h" \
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
src/raygui_ext.pengu   capa experimental de controles y buffers de raygui
src/rcamera_ext.pengu  capa experimental de cámara 3D segura
native/raylib.d.pengu  API de raylib
native/raymath.d.pengu API de raymath
native/rcamera.d.pengu API de rcamera
native/rlgl.d.pengu    API de rlgl
native/raygui.d.pengu  API de raygui
native/src/            unidades de implementación C y shims de la capa extendida
vendor/raylib/         fuentes vendorizadas de raylib 6.5-dev
vendor/raygui/         cabecera vendorizada de raygui 5.0
examples/              smoke, window, phase0-3 y showcase
tests/                 headless.pengu y graphics.pengu
docs/                  guías de las capas y de verificación
scripts/verify.sh      formato, diagnósticos y tests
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

Con `pengu add`, el proyecto consumidor hereda `[native]` del paquete y compila
las fuentes vendorizadas automáticamente. Para importar desde un paquete
instalado usa `invoke "std/raylib_penguscript/native/raylib.d"` o
`invoke "std/raylib_penguscript/src/raylib_ext"` (según cómo lo registre el
proyecto) en lugar de rutas relativas.

## Licencia

Los enlaces generados se distribuyen con la licencia Zlib de raylib. Consulta
`LICENSE`.
